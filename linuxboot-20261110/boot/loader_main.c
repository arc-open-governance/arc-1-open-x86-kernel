/* Original ARC lretq handoff loader used to exercise startup_64. */
#include <arc/defs.h>

extern u64 loader_bp;
extern u32 loader_mbi;
void jump_to_startup32(u32 pref, u32 bp);
void lretq_to_startup64(u32 entry64, u32 bp, u32 pml4, u32 gdtr);

struct e820_entry {
	u64 addr;
	u64 size;
	u32 type;
} __attribute__((packed));

struct gdtr {
	u16 limit;
	u64 base;
} __attribute__((packed));



static void lser_putc(char c)
{
	int g = 100000;
	while (!(inb(COM1 + 5) & 0x20) && g--)
		;
	outb(COM1, (u8)c);
}

static void lser_puts(const char *s)
{
	while (*s) {
		if (*s == '\n')
			lser_putc('\r');
		lser_putc(*s++);
	}
}

static int lhas(const char *s, const char *key)
{
	size_t k = 0;

	if (!s || !key)
		return 0;
	while (key[k])
		k++;
	while (*s) {
		size_t i = 0;
		while (i < k && s[i] == key[i])
			i++;
		if (i == k && (s[k] == 0 || s[k] == ' '))
			return 1;
		s++;
	}
	return 0;
}

static void *lmemcpy(void *d, const void *s, size_t n)
{
	u8 *dd = d;
	const u8 *ss = s;
	while (n--)
		*dd++ = *ss++;
	return d;
}

static void *lmemset(void *d, int c, size_t n)
{
	u8 *dd = d;
	while (n--)
		*dd++ = (u8)c;
	return d;
}

void loader_main(void)
{
	u8 *lbp = (u8 *)(uintptr_t)loader_bp;
	u32 ramdisk = 0, ramdisk_sz = 0, cmdline = 0;
	u8 *image;
	u8 setup_sects;
	u32 syssize;
	u64 pref;
	u32 pm_off;
	u8 *dst;
	u8 *nbp = (u8 *)0x90000UL;
	u8 *ncmd = (u8 *)0x98000UL;
	u8 *src_e820;
	u8 entries;
	struct gdtr *gdtr = (struct gdtr *)0x33000UL;
	u64 *gdt = (u64 *)0x33100UL;
	u64 *pml4 = (u64 *)0x30000UL;
	u64 *pdpt = (u64 *)0x31000UL;
	u64 *pd = (u64 *)0x32000UL;
	u32 i;

	/* Local boot_params header view at +0x1F1 */
	if (loader_mbi) {
		u32 *mbi = (u32 *)(uintptr_t)loader_mbi;
		u32 flags = mbi[0];
		if (flags & (1u << 2))
			cmdline = mbi[4];
		if ((flags & (1u << 3)) && mbi[5]) {
			u32 *mod = (u32 *)(uintptr_t)mbi[6];
			ramdisk = mod[0];
			ramdisk_sz = mod[1] - mod[0];
		}
		lser_puts("ARC_LOADER_MULTIBOOT\n");
	} else if (!lbp) {
		lser_puts("ARC_LOADER_NO_BP\n");
		cpu_halt();
	} else {
		ramdisk = *(u32 *)(lbp + 0x218);
		ramdisk_sz = *(u32 *)(lbp + 0x21C);
		cmdline = *(u32 *)(lbp + 0x228);
	}
	if (!ramdisk || !ramdisk_sz) {
		lser_puts("ARC_LOADER_NO_INITRD\n");
		cpu_halt();
	}
	image = (u8 *)(uintptr_t)ramdisk;
	if (*(u32 *)(image + 0x202) != HDRS_MAGIC) {
		lser_puts("ARC_LOADER_BAD_IMAGE\n");
		cpu_halt();
	}
	setup_sects = image[0x1F1];
	if (!setup_sects)
		setup_sects = 4;
	pm_off = ((u32)setup_sects + 1) * 512;
	syssize = *(u32 *)(image + 0x1F4);
	pref = *(u64 *)(image + 0x258);
	if (!pref)
		pref = KERNEL_PHYS;
	dst = (u8 *)(uintptr_t)pref;
	lser_puts("ARC_LOADER_COPY\n");
	lmemcpy(dst, image + pm_off, (size_t)syssize * 16);

	lmemset(nbp, 0, 4096);
	/* Copy setup header as a published-protocol loader must. */
	{
		u8 jmp_off = image[0x201];
		u32 hlen = 0x202 + jmp_off - 0x1F1;
		if (hlen > 256)
			hlen = 256;
		lmemcpy(nbp + 0x1F1, image + 0x1F1, hlen);
	}
	/* Live e820: prefer Multiboot mmap (what this loader actually saw).
	 * Never substitute the stale fw-1.01 table from ps4-kexec.
	 */
	entries = 0;
	if (loader_mbi) {
		u32 *mbi = (u32 *)(uintptr_t)loader_mbi;
		if (mbi[0] & (1u << 6)) {
			u32 len = mbi[11];
			u8 *mm = (u8 *)(uintptr_t)mbi[12];
			u32 off = 0;
			struct e820_entry *dst = (struct e820_entry *)(nbp + 0x2D0);
			while (off < len && entries < 128) {
				u32 sz = *(u32 *)(mm + off);
				u64 addr = *(u64 *)(mm + off + 4);
				u64 size = *(u64 *)(mm + off + 12);
				u32 type = *(u32 *)(mm + off + 20);
				dst[entries].addr = addr;
				dst[entries].size = size;
				dst[entries].type = type;
				entries++;
				off += sz + 4;
			}
		}
	} else if (lbp && lbp[0x1E8]) {
		entries = lbp[0x1E8];
		src_e820 = lbp + 0x2D0;
		lmemcpy(nbp + 0x2D0, src_e820, (size_t)entries * 20);
	}
	if (!entries) {
		struct e820_entry *dst = (struct e820_entry *)(nbp + 0x2D0);
		/* Deterministic fallback matching a 128MiB QEMU PC map. */
		dst[0].addr = 0; dst[0].size = 0x9FC00; dst[0].type = E820_RAM;
		dst[1].addr = 0x9FC00; dst[1].size = 0x400; dst[1].type = E820_RESERVED;
		dst[2].addr = 0xF0000; dst[2].size = 0x10000; dst[2].type = E820_RESERVED;
		dst[3].addr = 0x100000; dst[3].size = 0x7F00000; dst[3].type = E820_RAM;
		entries = 4;
	}
	nbp[0x1E8] = (u8)entries;
	if (cmdline) {
		size_t n = 0;
		const char *s = (const char *)(uintptr_t)cmdline;
		while (s[n] && n < 2047) {
			ncmd[n] = (u8)s[n];
			n++;
		}
		ncmd[n] = 0;
		*(u32 *)(nbp + 0x228) = 0x98000;
	}
	*(u8 *)(nbp + 0x210) = 0xB0; /* type_of_loader: QEMU-class */

	if (lhas((const char *)(uintptr_t)cmdline, "arc_neg=dirty_sentinel"))
		nbp[0x1EF] = 0xA5;
	if (lhas((const char *)(uintptr_t)cmdline, "arc_neg=e820_zero"))
		nbp[0x1E8] = 0;
	if (lhas((const char *)(uintptr_t)cmdline, "arc_neg=e820_overflow"))
		nbp[0x1E8] = 200;
	if (lhas((const char *)(uintptr_t)cmdline, "arc_neg=e820_wrap")) {
		struct e820_entry *e = (struct e820_entry *)(nbp + 0x2D0);
		e[0].addr = 0xFFFFFFFFFFFFF000ULL;
		e[0].size = 0x2000;
		e[0].type = E820_RAM;
		if (nbp[0x1E8] == 0)
			nbp[0x1E8] = 1;
	}
	if (lhas((const char *)(uintptr_t)cmdline, "arc_neg=kern_not_ram")) {
		struct e820_entry *e = (struct e820_entry *)(nbp + 0x2D0);
		e[0].addr = 0; e[0].size = 0x9FC00; e[0].type = E820_RAM;
		e[1].addr = 0x100000; e[1].size = 0x100000; e[1].type = E820_RAM;
		nbp[0x1E8] = 2;
	}
	if (lhas((const char *)(uintptr_t)cmdline, "arc_neg=trunc_setup"))
		nbp[0x201] = 0x10;
	if (lhas((const char *)(uintptr_t)cmdline, "arc_neg=overlap")) {
		struct e820_entry *e = (struct e820_entry *)(nbp + 0x2D0);
		e[0].addr = 0; e[0].size = 0x200000; e[0].type = E820_RAM;
		e[1].addr = 0x100000; e[1].size = 0x200000; e[1].type = E820_RESERVED;
		nbp[0x1E8] = 2;
	}
	if (lhas((const char *)(uintptr_t)cmdline, "arc_neg=bad_magic"))
		*(u32 *)(nbp + 0x202) = 0;

	/* Fresh identity map 0-1GiB so startup_64 can verify it. */
	lmemset(pml4, 0, 4096);
	lmemset(pdpt, 0, 4096);
	lmemset(pd, 0, 4096);
	pml4[0] = (u64)(uintptr_t)pdpt | PTE_P | PTE_W;
	pdpt[0] = (u64)(uintptr_t)pd | PTE_P | PTE_W;
	for (i = 0; i < 512; i++)
		pd[i] = ((u64)i << 21) | PTE_P | PTE_W | PTE_PS;

	if (lhas((const char *)(uintptr_t)cmdline, "arc_loader=noident")) {
		u64 *pt = (u64 *)0x34000UL;
		for (i = 0; i < 512; i++)
			pt[i] = ((u64)i << 12) | PTE_P | PTE_W;
		pt[0x90000 >> 12] = 0;
		pd[0] = (u64)(uintptr_t)pt | PTE_P | PTE_W;
		lser_puts("ARC_LOADER_NOIDENT\n");
	}

	gdt[0] = 0;
	gdt[1] = 0;
	gdt[2] = 0x00af9a000000ffffULL;
	gdt[3] = 0x00cf92000000ffffULL;
	gdtr->limit = 32 - 1;
	gdtr->base = (u64)(uintptr_t)gdt;

	if (lhas((const char *)(uintptr_t)cmdline, "arc_loader=entry32")) {
		lser_puts("ARC_LOADER_ENTRY32\n");
		jump_to_startup32((u32)pref, (u32)(uintptr_t)nbp);
	}
	if (lhas((const char *)(uintptr_t)cmdline, "arc_loader=entry64_nopg")) {
		lser_puts("ARC_LOADER_ENTRY64_NOPG\n");
		jump_to_startup32((u32)pref + 0x200, (u32)(uintptr_t)nbp);
	}
	lser_puts("ARC_LOADER_LRETQ\n");
	lretq_to_startup64((u32)(pref + 0x200), (u32)(uintptr_t)nbp,
			   (u32)(uintptr_t)pml4, (u32)(uintptr_t)gdtr);
}

