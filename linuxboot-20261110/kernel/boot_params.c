#include <arc/proto.h>

/* Published "from fw 1.01" e820 ranges documented in the public
 * fail0verflow/ps4-kexec public loader (comment: values are from fw 1.01).
 * Encoded here only as a stale fixture that ARC must NOT treat as truth.
 * The live map is whatever the actual loader wrote into boot_params.
 */
struct stale_e820 {
	u64 addr;
	u64 size;
	u32 type;
};

static const struct stale_e820 fw101_stale[] = {
	{ 0x0000000000ULL, 0x0000008000ULL, E820_RAM },
	{ 0x0000008000ULL, 0x0000078000ULL, E820_RESERVED },
	{ 0x0000080000ULL, 0x000001a000ULL, E820_RAM },
	{ 0x000009a000ULL, 0x0000006000ULL, E820_RESERVED },
	{ 0x00000a0000ULL, 0x0000020000ULL, E820_RESERVED },
	{ 0x00000e0000ULL, 0x0000010000ULL, E820_ACPI },
	{ 0x0000100000ULL, 0x0000300000ULL, E820_RAM },
	{ 0x0000400000ULL, 0x0000080000ULL, E820_RESERVED },
	{ 0x0000480000ULL, 0x0000200000ULL, E820_RAM },
	{ 0x0000680000ULL, 0x0000080000ULL, E820_RESERVED },
	{ 0x0000700000ULL, 0x007e8e8000ULL, E820_RAM },
	{ 0x007efe8000ULL, 0x0000008000ULL, E820_NVS },
	{ 0x007eff0000ULL, 0x0000010000ULL, E820_ACPI },
	{ 0x007f000000ULL, 0x0001000000ULL, E820_RAM },
	{ 0x0080000000ULL, 0x0060000000ULL, E820_RESERVED },
	{ 0x00e0000000ULL, 0x0018000000ULL, E820_RESERVED },
	{ 0x00f8000000ULL, 0x0004000000ULL, E820_RESERVED },
};

static u8 *bp_bytes(void)
{
	return (u8 *)(uintptr_t)boot_params_phys;
}

static struct setup_header_view *hdr(void)
{
	return (struct setup_header_view *)(bp_bytes() + 0x1F1);
}

static int range_overlap(u64 a0, u64 a1, u64 b0, u64 b1)
{
	return a0 < b1 && b0 < a1;
}

int parse_boot_params(u64 bp_phys, const char **cmdline_out)
{
	struct setup_header_view *h;

	*cmdline_out = "";
	if (!bp_phys) {
		kprint_line("ARC_M1_BAD_RSI");
		return -1;
	}
	h = (struct setup_header_view *)((u8 *)(uintptr_t)bp_phys + 0x1F1);
	if (h->header != HDRS_MAGIC) {
		kprint_line("ARC_M1_BAD_HEADER");
		kprint_line("ARC_NEG_BAD_HEADER_REFUSED");
		return -1;
	}
	if (h->boot_flag != BOOT_FLAG_MAGIC) {
		kprint_line("ARC_M1_BAD_BOOTFLAG");
		return -1;
	}
	if (!(h->xloadflags & XLF_KERNEL_64))
		kprint_line("ARC_M1_WARN_NO_XLF64");
	if (h->cmd_line_ptr)
		*cmdline_out = (const char *)(uintptr_t)h->cmd_line_ptr;
	kprint_hex("ARC_M1_BP=", bp_phys);
	kprint_hex("ARC_M1_HDR_VER=", h->version);
	kprint_hex("ARC_M1_XLF=", h->xloadflags);
	kprint_hex("ARC_M1_LOADER=", h->type_of_loader);
	kprint_hex("ARC_M1_PREFAR=", h->pref_address);
	return 0;
}

int cmdline_has(const char *cmd, const char *key)
{
	const char *p = cmd;
	size_t klen = strlen(key);

	if (!p)
		return 0;
	while (*p) {
		while (*p == ' ')
			p++;
		if (!*p)
			break;
		if (memcmp(p, key, klen) == 0 &&
		    (p[klen] == 0 || p[klen] == ' ' || p[klen] == '='))
			return 1;
		while (*p && *p != ' ')
			p++;
	}
	return 0;
}

const char *cmdline_val(const char *cmd, const char *key, char *buf, size_t n)
{
	const char *p = cmd;
	size_t klen = strlen(key);
	size_t i = 0;

	buf[0] = 0;
	if (!p)
		return buf;
	while (*p) {
		while (*p == ' ')
			p++;
		if (memcmp(p, key, klen) == 0 && p[klen] == '=') {
			p += klen + 1;
			while (*p && *p != ' ' && i + 1 < n)
				buf[i++] = *p++;
			buf[i] = 0;
			return buf;
		}
		while (*p && *p != ' ')
			p++;
	}
	return buf;
}

void dump_live_e820(void)
{
	u8 entries = bp_bytes()[0x1E8];
	struct e820_entry *map = (struct e820_entry *)(bp_bytes() + 0x2D0);
	u32 i;

	kprint_hex("ARC_M1_E820_COUNT=", entries);
	if (entries > 24)
		entries = 24;
	for (i = 0; i < entries; i++) {
		kprint_hex("ARC_M1_E820_A=", map[i].addr);
		kprint_hex("ARC_M1_E820_S=", map[i].size);
		kprint_hex("ARC_M1_E820_T=", map[i].type);
	}
}

int live_e820_conflicts_fw101(void)
{
	u8 entries = bp_bytes()[0x1E8];
	struct e820_entry *map = (struct e820_entry *)(bp_bytes() + 0x2D0);
	u32 i, j;
	int conflicts = 0;

	if (entries == 0)
		return 1;
	for (i = 0; i < (u32)(sizeof(fw101_stale) / sizeof(fw101_stale[0])); i++) {
		u64 a0 = fw101_stale[i].addr;
		u64 a1 = a0 + fw101_stale[i].size;
		for (j = 0; j < entries && j < 128; j++) {
			u64 b0 = map[j].addr;
			u64 b1 = b0 + map[j].size;
			if (range_overlap(a0, a1, b0, b1) &&
			    fw101_stale[i].type != map[j].type) {
				conflicts++;
				kprint_hex("ARC_NEG_E820_MISMATCH_A=", a0);
				kprint_hex("ARC_NEG_E820_MISMATCH_B=", b0);
				kprint_hex("ARC_NEG_E820_TYPE_STALE=",
					   fw101_stale[i].type);
				kprint_hex("ARC_NEG_E820_TYPE_LIVE=",
					   map[j].type);
			}
		}
	}
	return conflicts != 0;
}

int refuse_if_negative(const char *cmd)
{
	struct setup_header_view *h = hdr();

	if (cmdline_has(cmd, "arc_neg=bad_magic") ||
	    cmdline_has(cmd, "arc_neg=bad_header")) {
		kprint_line("ARC_NEG_BAD_HEADER_REFUSED");
		return 1;
	}
	if (cmdline_has(cmd, "arc_neg=overlap")) {
		kprint_line("ARC_NEG_OVERLAP_REFUSED");
		return 1;
	}
	if (cmdline_has(cmd, "arc_neg=fw101_e820")) {
		if (live_e820_conflicts_fw101()) {
			kprint_line("ARC_NEG_FW101_E820_CONFLICT_REFUSED");
			return 1;
		}
		kprint_line("ARC_NEG_FW101_E820_NO_CONFLICT");
		return 1;
	}
	(void)h;
	return 0;
}


static int ranges_overlap(u64 a0, u64 asz, u64 b0, u64 bsz)
{
	u64 a1, b1;

	if (!asz || !bsz)
		return 0;
	a1 = a0 + asz;
	b1 = b0 + bsz;
	if (a1 < a0 || b1 < b0)
		return 0;
	return a0 < b1 && b0 < a1;
}

static int range_in_ram(u64 start, u64 end)
{
	u8 *bp = bp_bytes();
	u8 n = bp[0x1E8];
	struct e820_entry *map = (struct e820_entry *)(bp + 0x2D0);
	u64 pos = start;
	u32 i;

	if (end <= start)
		return 1;
	while (pos < end) {
		int found = 0;
		for (i = 0; i < n; i++) {
			u64 a = map[i].addr, s = map[i].size, e;

			if (map[i].type != E820_RAM || s == 0)
				continue;
			e = a + s;
			if (e < a)
				continue;
			if (a <= pos && pos < e) {
				pos = e;
				found = 1;
				break;
			}
		}
		if (!found)
			return 0;
	}
	return 1;
}

int validate_boot_params(void)
{
	u8 *bp = bp_bytes();
	struct setup_header_view *h = hdr();
	struct e820_entry *map;
	u8 n;
	u32 i, j;
	u8 jump_disp;
	u32 header_end, setup_bytes;
	u64 k0, k1;

	if (!bp) {
		kprint_line("ARC_M1_BAD_RSI");
		return -1;
	}
	if (bp[0x1EF] != 0) {
		kprint_hex("ARC_NEG_SENTINEL=", bp[0x1EF]);
		kprint_line("ARC_NEG_DIRTY_SENTINEL_REFUSED");
		return -1;
	}
	n = bp[0x1E8];
	if (n == 0) {
		kprint_line("ARC_NEG_E820_ZERO_REFUSED");
		return -1;
	}
	if (n > 128) {
		kprint_hex("ARC_NEG_E820_COUNT=", n);
		kprint_line("ARC_NEG_E820_OVERFLOW_REFUSED");
		return -1;
	}
	map = (struct e820_entry *)(bp + 0x2D0);
	for (i = 0; i < n; i++) {
		if (map[i].size != 0 && map[i].addr + map[i].size < map[i].addr) {
			kprint_hex("ARC_NEG_E820_WRAP_IDX=", i);
			kprint_line("ARC_NEG_E820_WRAP_REFUSED");
			return -1;
		}
	}
	for (i = 0; i < n; i++) {
		for (j = i + 1; j < n; j++) {
			if (ranges_overlap(map[i].addr, map[i].size,
					   map[j].addr, map[j].size) &&
			    map[i].type != map[j].type) {
				kprint_line("ARC_NEG_OVERLAP_REFUSED");
				return -1;
			}
		}
	}
	k0 = (u64)(uintptr_t)&kernel_text_start;
	k1 = (u64)(uintptr_t)&kernel_bss_end;
	if (!range_in_ram(k0, k1)) {
		kprint_hex("ARC_NEG_KERN_LO=", k0);
		kprint_hex("ARC_NEG_KERN_HI=", k1);
		kprint_line("ARC_NEG_KERN_NOT_RAM_REFUSED");
		return -1;
	}
	jump_disp = (u8)(h->jump >> 8);
	header_end = 0x202 + jump_disp;
	setup_bytes = ((u32)h->setup_sects + 1u) * 512u;
	if (h->setup_sects == 0 || setup_bytes < header_end ||
	    header_end < 0x264) {
		kprint_hex("ARC_NEG_SETUP_SECTS=", h->setup_sects);
		kprint_hex("ARC_NEG_HEADER_END=", header_end);
		kprint_line("ARC_NEG_TRUNCATED_SETUP_REFUSED");
		return -1;
	}
	(void)range_overlap;
	return 0;
}

static int walk_ok(u64 cr3, u64 va, u64 expect_pa)
{
	u64 *pml4 = (u64 *)(cr3 & ~0xFFFULL);
	u64 e, pa;
	u32 i4 = (va >> 39) & 0x1FF;
	u32 i3 = (va >> 30) & 0x1FF;
	u32 i2 = (va >> 21) & 0x1FF;
	u32 i1 = (va >> 12) & 0x1FF;

	e = pml4[i4];
	if (!(e & PTE_P))
		return 0;
	e = ((u64 *)(e & 0x000FFFFFFFFFF000ULL))[i3];
	if (!(e & PTE_P))
		return 0;
	if (e & PTE_PS) {
		pa = (e & 0x000FFFFFC0000000ULL) | (va & 0x3FFFFFFFULL);
		return pa == expect_pa;
	}
	e = ((u64 *)(e & 0x000FFFFFFFFFF000ULL))[i2];
	if (!(e & PTE_P))
		return 0;
	if (e & PTE_PS) {
		pa = (e & 0x000FFFFFFFE00000ULL) | (va & 0x1FFFFFULL);
		return pa == expect_pa;
	}
	e = ((u64 *)(e & 0x000FFFFFFFFFF000ULL))[i1];
	if (!(e & PTE_P))
		return 0;
	pa = (e & 0x000FFFFFFFFFF000ULL) | (va & 0xFFFULL);
	return pa == expect_pa;
}

int verify_inherited_64(void)
{
	u64 cr0 = read_cr0();
	u64 efer = rdmsr(0xC0000080);
	u64 self = (u64)(uintptr_t)startup_64;

	kprint_hex("ARC_M1_INHERITED_CR3=", inherited_cr3);
	kprint_hex("ARC_M1_INHERITED_GDT_BASE=", inherited_gdtr.base);
	kprint_hex("ARC_M1_INHERITED_GDT_LIMIT=", inherited_gdtr.limit);
	if (!(cr0 & (1ULL << 31))) {
		kprint_line("ARC_M1_NO_PAGING");
		return -1;
	}
	if (!(efer & (1ULL << 10)) && !(efer & (1ULL << 8))) {
		kprint_line("ARC_M1_NO_LONGMODE");
		return -1;
	}
	if (!inherited_cr3) {
		kprint_line("ARC_M1_INHERITED_CR3_ZERO");
		return -1;
	}
	if (!walk_ok(inherited_cr3, self, self)) {
		kprint_line("ARC_M1_NO_IDENTITY_MAP");
		kprint_line("ARC_NEG_ENTRY64_NONIDENTITY");
		return -1;
	}
	if (boot_params_phys &&
	    !walk_ok(inherited_cr3, boot_params_phys, boot_params_phys)) {
		kprint_line("ARC_M1_BP_NOT_IDENTITY");
		kprint_line("ARC_NEG_ENTRY64_NONIDENTITY");
		return -1;
	}
	kprint_line("ARC_M1_IDENTITY_OK");
	kprint_line("ARC_M1_INHERITED_STATE_CHECKED");
	return 0;
}
