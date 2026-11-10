#include <arc/proto.h>

extern void isr_0(void);
extern void isr_1(void);
extern void isr_2(void);
extern void isr_3(void);
extern void isr_4(void);
extern void isr_5(void);
extern void isr_6(void);
extern void isr_7(void);
extern void isr_8(void);
extern void isr_9(void);
extern void isr_10(void);
extern void isr_11(void);
extern void isr_12(void);
extern void isr_13(void);
extern void isr_14(void);
extern void isr_15(void);
extern void isr_16(void);
extern void isr_17(void);
extern void isr_18(void);
extern void isr_19(void);
extern void isr_20(void);
extern void isr_21(void);
extern void isr_22(void);
extern void isr_23(void);
extern void isr_24(void);
extern void isr_25(void);
extern void isr_26(void);
extern void isr_27(void);
extern void isr_28(void);
extern void isr_29(void);
extern void isr_30(void);
extern void isr_31(void);
extern void isr_32(void);
extern void isr_128(void);
extern void syscall_entry(void);

static u64 idt[256 * 2];
static struct idtr idtr;
static void *const early_isrs[] = {
	isr_0, isr_1, isr_2, isr_3, isr_4, isr_5, isr_6, isr_7,
	isr_8, isr_9, isr_10, isr_11, isr_12, isr_13, isr_14, isr_15,
	isr_16, isr_17, isr_18, isr_19, isr_20, isr_21, isr_22, isr_23,
	isr_24, isr_25, isr_26, isr_27, isr_28, isr_29, isr_30, isr_31,
};

static volatile u32 probe_vec;
static volatile u32 probe_armed;
static volatile u64 probe_resume;
static volatile u32 probe_hits;

static void set_gate(u32 vec, void *fn, u8 ist, u8 dpl)
{
	u64 off = (u64)(uintptr_t)fn;
	u64 lo, hi;
	u64 type = 0x8Eull | ((u64)dpl << 5);

	lo = (off & 0xFFFF) | ((u64)KERNEL_CS << 16) |
	     ((u64)ist << 32) | (type << 40) |
	     (((off >> 16) & 0xFFFF) << 48);
	hi = off >> 32;
	idt[vec * 2] = lo;
	idt[vec * 2 + 1] = hi;
}

static int user_cs(u64 cs)
{
	return (cs & 3) == 3;
}

void isr_dispatch(struct interrupt_frame *f)
{
	if (probe_armed && f->vec == probe_vec && !user_cs(f->cs) &&
	    probe_resume) {
		probe_hits++;
		f->rip = probe_resume;
		probe_armed = 0;
		return;
	}

	if (f->vec == VEC_IRQ0) {
		timer_ticks++;
		outb(0x20, 0x20);
		if (timer_ticks <= 8)
			kprint_hex("ARC_M4_TIMER_IRQ=", timer_ticks);
		sched_on_irq(f);
		return;
	}

	if (f->vec == VEC_SYSCALL80) {
		syscall_dispatch(f);
		return;
	}

	if (user_cs(f->cs) && current_task()) {
		kprint_hex("ARC_M5_USER_FAULT_VEC=", f->vec);
		kprint_hex("ARC_M5_USER_FAULT_ERR=", f->err);
		kprint_hex("ARC_M5_USER_FAULT_CR2=", read_cr2());
		task_kill(current_task(), "user-fault", read_cr2());
		sched_resume_other(f);
		return;
	}

	kprint_hex("ARC_PANIC_VEC=", f->vec);
	kprint_hex("ARC_PANIC_ERR=", f->err);
	kprint_hex("ARC_PANIC_RIP=", f->rip);
	kprint_hex("ARC_PANIC_CR2=", read_cr2());
	cpu_halt();
}

void idt_init(void)
{
	u32 i;

	memset(idt, 0, sizeof(idt));
	for (i = 0; i < 32; i++)
		set_gate(i, early_isrs[i], 0, 0);
	set_gate(VEC_DE, isr_0, IST_DE, 0);
	set_gate(VEC_UD, isr_6, IST_UD, 0);
	set_gate(VEC_DF, isr_8, IST_DF, 0);
	set_gate(VEC_GP, isr_13, IST_GP, 0);
	set_gate(VEC_PF, isr_14, IST_PF, 0);
	set_gate(VEC_IRQ0, isr_32, 0, 0);
	set_gate(VEC_SYSCALL80, isr_128, 0, 3);
	idtr.limit = sizeof(idt) - 1;
	idtr.base = (u64)(uintptr_t)idt;
	asm volatile("lidt %0" : : "m"(idtr));
	kprint_line("ARC_M3_IDT_LOADED");
	kprint_line("ARC_M3_DF_HANDLER_INSTALLED");

	/* Enable SYSCALL/SYSRET: STAR / LSTAR / FMASK / EFER.SCE */
	wrmsr(0xC0000081,
	      ((u64)USER32_CS << 48) | ((u64)KERNEL_CS << 32));
	wrmsr(0xC0000082, (u64)(uintptr_t)syscall_entry);
	wrmsr(0xC0000084, (1ULL << 9) | (1ULL << 8) | (1ULL << 18));
	wrmsr(0xC0000080, rdmsr(0xC0000080) | 1ULL);
	kprint_line("ARC_M3_SYSCALL_ARMED");
}

int run_idt_probes(void)
{
	int ok = 1;
	u64 guard = STACK_AREA + 0x1000;
	u32 before;

	before = probe_hits;
	probe_armed = 1;
	probe_vec = VEC_UD;
	asm volatile(
		"leaq 1f(%%rip), %%rax\n"
		"movq %%rax, %0\n"
		"ud2\n"
		"1:\n"
		: "+m"(probe_resume)
		:
		: "rax", "memory");
	probe_armed = 0;
	probe_vec = 0;
	if (probe_hits <= before) {
		kprint_line("ARC_M3_UD_FAIL");
		ok = 0;
	} else {
		kprint_line("ARC_M3_UD_OK");
	}

	before = probe_hits;
	probe_armed = 1;
	probe_vec = VEC_DE;
	asm volatile(
		"leaq 1f(%%rip), %%r8\n"
		"movq %%r8, %0\n"
		"xorl %%eax, %%eax\n"
		"xorl %%edx, %%edx\n"
		"divl %%eax\n"
		"1:\n"
		: "+m"(probe_resume)
		:
		: "rax", "rdx", "r8", "memory");
	probe_armed = 0;
	probe_vec = 0;
	if (probe_hits <= before) {
		kprint_line("ARC_M3_DE_FAIL");
		ok = 0;
	} else {
		kprint_line("ARC_M3_DE_OK");
	}

	before = probe_hits;
	probe_armed = 1;
	probe_vec = VEC_GP;
	asm volatile(
		"leaq 1f(%%rip), %%rax\n"
		"movq %%rax, %0\n"
		"mov $0x123, %%ax\n"
		"mov %%ax, %%ds\n"
		"1:\n"
		: "+m"(probe_resume)
		:
		: "rax", "memory");
	probe_vec = 0;
	asm volatile("mov %0, %%ax; mov %%ax, %%ds" : : "r"((u16)KERNEL_DS) : "ax");
	if (probe_hits <= before) {
		kprint_line("ARC_M3_GP_FAIL");
		ok = 0;
	} else {
		kprint_line("ARC_M3_GP_OK");
	}

	before = probe_hits;
	probe_armed = 1;
	probe_vec = VEC_PF;
	asm volatile(
		"leaq 1f(%%rip), %%rax\n"
		"movq %%rax, %0\n"
		"movb $1, %1\n"
		"1:\n"
		: "+m"(probe_resume), "=m"(*(volatile u8 *)(uintptr_t)guard)
		:
		: "rax", "memory");
	probe_armed = 0;
	probe_vec = 0;
	if (probe_hits <= before) {
		kprint_line("ARC_M3_PF_FAIL");
		ok = 0;
	} else {
		kprint_line("ARC_M3_PF_OK");
		kprint_line("ARC_M2_GUARD_OK");
	}

	/* Real #DF: break the #PF IST so the next unmapped access double-faults
	 * while delivering #PF, then catch #DF on its dedicated IST stack.
	 */
	{
		u64 saved = tss_get_ist(IST_PF);

		tss_set_ist(IST_PF, guard + 0x80);
		before = probe_hits;
		probe_armed = 1;
		probe_vec = VEC_DF;
		asm volatile(
			"leaq 1f(%%rip), %%rax\n"
			"movq %%rax, %0\n"
			"movb $1, %1\n"
			"1:\n"
			: "+m"(probe_resume), "=m"(*(volatile u8 *)(uintptr_t)guard)
			:
			: "rax", "memory");
		probe_armed = 0;
		probe_vec = 0;
		tss_set_ist(IST_PF, saved);
		if (probe_hits <= before) {
			kprint_line("ARC_M3_DF_FAIL");
			ok = 0;
		} else {
			kprint_hex("ARC_M3_DF_IST=", tss_get_ist(IST_DF));
			kprint_line("ARC_M3_DF_OK");
		}
	}
	return ok;
}
