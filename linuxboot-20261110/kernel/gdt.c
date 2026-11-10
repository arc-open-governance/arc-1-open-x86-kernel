#include <arc/proto.h>

static u64 gdt[16];
static struct gdtr gdtr;
static struct tss64 tss;

static void set_tss_desc(u32 sel_index, u64 base)
{
	u64 limit = sizeof(tss) - 1;
	u64 low, high;

	low = (limit & 0xFFFF) | ((base & 0xFFFFFF) << 16) |
	      (0x89ULL << 40) | ((limit & 0xF0000) << 32) |
	      ((base & 0xFF000000ULL) << 32);
	high = (base >> 32);
	gdt[sel_index] = low;
	gdt[sel_index + 1] = high;
}

void tss_set_rsp0(u64 rsp0)
{
	tss.rsp0 = rsp0;
}

void tss_set_ist(u32 ist, u64 top)
{
	if (ist >= 1 && ist <= 7)
		tss.ist[ist - 1] = top;
}

u64 tss_get_ist(u32 ist)
{
	if (ist >= 1 && ist <= 7)
		return tss.ist[ist - 1];
	return 0;
}

void gdt_init(u64 tss_rsp0)
{
	memset(gdt, 0, sizeof(gdt));
	memset(&tss, 0, sizeof(tss));
	gdt[2] = 0x00af9a000000ffffULL; /* 0x10 kernel 64-bit CS */
	gdt[3] = 0x00cf92000000ffffULL; /* 0x18 kernel DS */
	gdt[4] = 0x00cf9a000000ffffULL; /* 0x20 user 32-bit CS (STAR) */
	gdt[5] = 0x00cff2000000ffffULL; /* 0x28 user DS */
	gdt[6] = 0x00affb000000ffffULL; /* 0x30 user 64-bit CS DPL3 */
	tss.rsp0 = tss_rsp0;
	tss.ist[IST_DF - 1] = STACK_AREA + 0x4000;
	tss.ist[IST_PF - 1] = STACK_AREA + 0x6000;
	tss.ist[IST_GP - 1] = STACK_AREA + 0x8000;
	tss.ist[IST_DE - 1] = STACK_AREA + 0xA000;
	tss.ist[IST_UD - 1] = STACK_AREA + 0xC000;
	tss.iomap_base = sizeof(tss);
	set_tss_desc(8, (u64)(uintptr_t)&tss); /* selector 0x40 */

	gdtr.limit = sizeof(gdt) - 1;
	gdtr.base = (u64)(uintptr_t)gdt;
	kprint_hex("ARC_M3_GDT_PREP=", gdtr.base);
	asm volatile("lgdt %0" : : "m"(gdtr));
	kprint_line("ARC_M3_LGDT_OK");
	asm volatile(
		"pushq %[cs]\n"
		"leaq 1f(%%rip), %%rax\n"
		"pushq %%rax\n"
		"lretq\n"
		"1:\n"
		"mov %[ds], %%ax\n"
		"mov %%ax, %%ds\n"
		"mov %%ax, %%es\n"
		"mov %%ax, %%ss\n"
		"mov %%ax, %%fs\n"
		"mov %%ax, %%gs\n"
		:
		: [cs] "i"(KERNEL_CS), [ds] "i"(KERNEL_DS)
		: "rax", "memory");
	kprint_line("ARC_M3_CS_RELOADED");
	asm volatile("ltr %%ax" : : "a"((u16)TSS_SEL));
	kprint_hex("ARC_M3_GDT_BASE=", gdtr.base);
	kprint_hex("ARC_M3_TSS_IST1=", tss.ist[0]);
	kprint_hex("ARC_M3_OWNED_CR3=", read_cr3());
}
