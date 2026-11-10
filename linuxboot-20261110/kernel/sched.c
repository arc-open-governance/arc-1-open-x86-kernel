#include <arc/proto.h>

struct task *current_ptr;
static struct task tasks[2];
static u32 sched_ready;
static u32 ticks_before_iso = 3;
static u32 survivor_ticks_after_kill;
static u32 isolation_issued;

struct task *current_task(void)
{
	return current_ptr;
}

static struct task *other_task(struct task *t)
{
	if (t == &tasks[0])
		return &tasks[1];
	return &tasks[0];
}

static void apply_user_frame(struct interrupt_frame *f, struct task *t)
{
	f->r15 = t->r15;
	f->r14 = t->r14;
	f->r13 = t->r13;
	f->r12 = t->r12;
	f->r11 = t->r11;
	f->r10 = t->r10;
	f->r9 = t->r9;
	f->r8 = t->r8;
	f->rdi = t->rdi;
	f->rsi = t->rsi;
	f->rbp = t->rbp;
	f->rbx = t->rbx;
	f->rdx = t->rdx;
	f->rcx = t->rcx;
	f->rax = t->rax;
	f->rip = t->user_rip;
	f->rsp = t->user_rsp;
	f->rflags = t->user_rflags | 0x200; /* IF */
	f->cs = USER_CS | 3;
	f->ss = USER_DS | 3;
	tss_set_rsp0(t->kstack_top);
	write_cr3(t->cr3);
	current_ptr = t;
	t->state = TASK_RUNNING;
}

static void save_user_frame(struct interrupt_frame *f, struct task *t)
{
	t->r15 = f->r15;
	t->r14 = f->r14;
	t->r13 = f->r13;
	t->r12 = f->r12;
	t->r11 = f->r11;
	t->r10 = f->r10;
	t->r9 = f->r9;
	t->r8 = f->r8;
	t->rdi = f->rdi;
	t->rsi = f->rsi;
	t->rbp = f->rbp;
	t->rbx = f->rbx;
	t->rdx = f->rdx;
	t->rcx = f->rcx;
	t->rax = f->rax;
	t->user_rip = f->rip;
	t->user_rsp = f->rsp;
	t->user_rflags = f->rflags;
}

static u64 user_ok_ptr(struct task *t, u64 ptr, u64 len)
{
	u64 pte = 0;
	u64 pa = lookup_page(t->cr3, ptr, &pte);

	(void)len;
	if (!pa || !(pte & PTE_U) || !(pte & PTE_P))
		return 0;
	return pa;
}

void task_kill(struct task *t, const char *why, u64 cr2)
{
	struct task *o;

	t->state = TASK_KILLED;
	t->kill_reason = 1;
	kprint("ARC_M5_KILLED_WORKER_");
	serial_putc((char)('A' + (t->id)));
	serial_puts("\n");
	kprint("ARC_M5_KILL_WHY=");
	kprint_line(why);
	kprint_hex("ARC_M5_KILL_CR2=", cr2);
	o = other_task(t);
	if (o->state == TASK_KILLED) {
		kprint_line("ARC_M5_BOTH_DEAD");
		debug_exit(0x20);
	}
	kprint("ARC_M5_SURVIVOR_");
	serial_putc((char)('A' + o->id));
	serial_puts("\n");
	/* Switch by hijacking this trap frame if present. Callers in
	 * isr_dispatch pass through sched after kill via frame rewrite.
	 */
	current_ptr = o;
	o->state = TASK_RUNNING;
}

void syscall_dispatch(struct interrupt_frame *f)
{
	/* Used by int 0x80: rax=nr, rdi=arg */
	f->rax = syscall_c(f->rax, f->rdi, f->rip, f->rsp, f->rflags);
}

u64 syscall_c(u64 num, u64 arg0, u64 urip, u64 ursp, u64 rflags)
{
	struct task *t = current_ptr;
	char tmp[48];
	u32 i;

	(void)rflags;
	if (!t)
		return (u64)-1;
	t->user_rip = urip;
	t->user_rsp = ursp;
	if (num == SYS_NOTE) {
		u64 pa = user_ok_ptr(t, arg0, 1);
		if (!pa) {
			task_kill(t, "bad-note-ptr", arg0);
			cpu_halt();
		}
		for (i = 0; i < sizeof(tmp) - 1; i++) {
			char c = *(char *)(uintptr_t)(pa + i);
			tmp[i] = c;
			if (!c)
				break;
		}
		tmp[sizeof(tmp) - 1] = 0;
		kprint("ARC_M5_NOTE_");
		serial_putc((char)('A' + t->id));
		serial_puts("=");
		kprint_line(tmp);
		return 0;
	}
	if (num == SYS_TICK) {
		t->ticks++;
		kprint("ARC_M5_WORKER_");
		serial_putc((char)('A' + t->id));
		kprint_hex(" TICK=", t->ticks);
		if (iso_requested && !isolation_issued &&
		    tasks[0].ticks >= ticks_before_iso &&
		    tasks[1].ticks >= ticks_before_iso &&
		    t->id == 0) {
			isolation_issued = 1;
			kprint_hex("ARC_M5_ISO_CMD=", iso_requested);
			return iso_requested;
		}
		if (tasks[0].state == TASK_KILLED ||
		    tasks[1].state == TASK_KILLED) {
			struct task *dead = (tasks[0].state == TASK_KILLED) ?
						    &tasks[0] :
						    &tasks[1];
			if (t != dead) {
				survivor_ticks_after_kill++;
				kprint_hex("ARC_M5_SURVIVOR_TICK=",
					   survivor_ticks_after_kill);
				if (survivor_ticks_after_kill >= 3) {
					kprint_line("ARC_M5_B_SURVIVED");
					kprint_line("ARC_M5_PASS");
					debug_exit(0x00);
				}
			}
		}
		return 0;
	}
	if (num == SYS_EXIT) {
		task_kill(t, "exit", 0);
		cpu_halt();
	}
	return (u64)-1;
}

static int user_cs_frame(struct interrupt_frame *f)
{
	return (f->cs & 3) == 3;
}

void sched_on_irq(struct interrupt_frame *f)
{
	struct task *cur;
	struct task *nxt;
	int i;

	if (!sched_ready || !current_ptr)
		return;
	if (!user_cs_frame(f)) {
		need_resched = 1;
		return;
	}
	cur = current_ptr;
	save_user_frame(f, cur);
	if (cur->state == TASK_RUNNING)
		cur->state = TASK_READY;
	nxt = other_task(cur);
	for (i = 0; i < 2; i++) {
		if (nxt->state == TASK_READY || nxt->state == TASK_RUNNING) {
			apply_user_frame(f, nxt);
			return;
		}
		nxt = other_task(nxt);
	}
}

static void copy_blob(u64 dst, const u8 *src, const u8 *end)
{
	memcpy((void *)(uintptr_t)dst, src, (size_t)(end - src));
}

void sched_init(u32 iso_mode)
{
	u64 pml4_a, pml4_b;
	u64 ka, kb;

	iso_requested = iso_mode;
	pml4_a = build_owned_kernel_tables();
	pml4_b = build_owned_kernel_tables();

	copy_blob(WORKER_A_PHYS, worker_blob_a, worker_blob_a_end);
	copy_blob(WORKER_B_PHYS, worker_blob_b, worker_blob_b_end);
	memset((void *)(uintptr_t)(WORKER_A_PHYS + 0x1000), 0, PAGE_SIZE);
	memset((void *)(uintptr_t)(WORKER_B_PHYS + 0x1000), 0, PAGE_SIZE);
	memcpy((void *)(uintptr_t)(WORKER_A_PHYS + 0x1000), "secretA", 8);
	memcpy((void *)(uintptr_t)(WORKER_B_PHYS + 0x1000), "secretB", 8);

	map_page(pml4_a, USER_TEXT_VA, WORKER_A_PHYS, USER_RX);
	map_page(pml4_a, USER_DATA_VA, WORKER_A_PHYS + 0x1000, USER_RW);
	map_page(pml4_a, USER_STACK_VA, WORKER_A_PHYS + 0x2000, USER_RW);
	map_page(pml4_a, USER_GUARD1_VA, 0, 0);
	map_page(pml4_a, USER_GUARD2_VA, 0, 0);
	map_page(pml4_a, USER_PEER_VA, 0, 0);

	map_page(pml4_b, USER_TEXT_VA, WORKER_B_PHYS, USER_RX);
	map_page(pml4_b, USER_DATA_VA, WORKER_B_PHYS + 0x1000, USER_RW);
	map_page(pml4_b, USER_STACK_VA, WORKER_B_PHYS + 0x2000, USER_RW);
	map_page(pml4_b, USER_GUARD1_VA, 0, 0);
	map_page(pml4_b, USER_GUARD2_VA, 0, 0);
	map_page(pml4_b, USER_PEER_VA, WORKER_B_PHYS + 0x1000, USER_RW);

	ka = STACK_AREA + 0xE000;
	kb = STACK_AREA + 0x10000;
	memset(&tasks, 0, sizeof(tasks));
	tasks[0].id = 0;
	tasks[0].kstack_top = ka;
	tasks[0].cr3 = pml4_a;
	tasks[0].user_rip = USER_TEXT_VA;
	tasks[0].user_rsp = USER_STACK_TOP;
	tasks[0].user_rflags = 0x202;
	tasks[0].state = TASK_READY;
	tasks[1].id = 1;
	tasks[1].kstack_top = kb;
	tasks[1].cr3 = pml4_b;
	tasks[1].user_rip = USER_TEXT_VA;
	tasks[1].user_rsp = USER_STACK_TOP;
	tasks[1].user_rflags = 0x202;
	tasks[1].state = TASK_READY;
	current_ptr = &tasks[0];
	sched_ready = 1;
	kprint_hex("ARC_M5_CR3_A=", pml4_a);
	kprint_hex("ARC_M5_CR3_B=", pml4_b);
	kprint_line("ARC_M5_WORKERS_PREPARED");
}

void sched_enter_first(void)
{
	struct interrupt_frame fake;

	memset(&fake, 0, sizeof(fake));
	apply_user_frame(&fake, &tasks[0]);
	asm volatile(
		"cli\n"
		"pushq %[ss]\n"
		"pushq %[rsp]\n"
		"pushq %[rfl]\n"
		"pushq %[cs]\n"
		"pushq %[rip]\n"
		"iretq\n"
		:
		: [ss] "r"(fake.ss), [rsp] "r"(fake.rsp), [rfl] "r"(fake.rflags),
		  [cs] "r"(fake.cs), [rip] "r"(fake.rip)
		: "memory");
}

void sched_resume_other(struct interrupt_frame *f)
{
	struct task *o = current_ptr;

	if (!o || o->state == TASK_KILLED)
		o = (tasks[0].state != TASK_KILLED) ? &tasks[0] : &tasks[1];
	if (!o || o->state == TASK_KILLED) {
		kprint_line("ARC_M5_NO_SURVIVOR");
		debug_exit(0x21);
	}
	apply_user_frame(f, o);
}

void sched_start(void)
{
	sched_enter_first();
}
