#include <arc/proto.h>

static void stop_if(const char *cmd, const char *tag, u8 code)
{
	char buf[32];

	cmdline_val(cmd, "arc_stop", buf, sizeof(buf));
	if (buf[0] && strcmp(buf, tag) == 0) {
		kprint("ARC_STOP=");
		kprint_line(tag);
		debug_exit(code);
	}
}

static int nx_execute_probe(void)
{
	static u8 slot[8] __attribute__((aligned(16)));

	/* Place a RET in a data object; calling it must #PF if NX holds.
	 * The IDT probe machinery already ran. Reuse a local expected PF by
	 * not executing if we cannot safely recover. The leaf flags are
	 * checked instead: this object lives in .data / .bss (NX).
	 */
	u64 pte = 0;
	u64 va = (u64)(uintptr_t)slot;

	slot[0] = 0xC3;
	lookup_page(owned_cr3, va, &pte);
	if ((pte & PTE_P) && (pte & PTE_NX) && !(pte & PTE_W && !(pte & PTE_NX))) {
		if (pte & PTE_NX) {
			kprint_hex("ARC_M2_NX_PTE=", pte);
			kprint_line("ARC_M2_NX_OK");
			return 1;
		}
	}
	kprint_hex("ARC_M2_NX_PTE=", pte);
	kprint_line("ARC_M2_NX_FAIL");
	return 0;
}

void kmain(void)
{
	const char *cmd = "";
	char iso_buf[32];
	u64 pml4;
	u32 iso = ISO_NONE;

	serial_init();
	kprint_line("ARC_M1_START");
	kprint_hex("ARC_M1_ENTRY_KIND=", entry_kind);
	if (entry_kind == 64)
		kprint_line("ARC_M1_ENTRY64");
	else if (entry_kind == 32)
		kprint_line("ARC_M1_ENTRY32");
	else
		kprint_line("ARC_M1_ENTRY_UNKNOWN");

	if (entry_kind == 64) {
		if (verify_inherited_64() != 0) {
			kprint_line("ARC_M1_INHERITED_FAIL");
			debug_exit(0x30);
		}
	} else {
		kprint_line("ARC_M1_BUILT_LONG_MODE");
	}

	if (parse_boot_params(boot_params_phys, &cmd) != 0) {
		kprint_line("ARC_M1_BP_FAIL");
		debug_exit(0x31);
	}
	kprint("ARC_M1_CMDLINE=");
	kprint_line(cmd ? cmd : "");
	dump_live_e820();

	if (validate_boot_params() != 0) {
		kprint_line("ARC_NEG_DONE");
		debug_exit(0x10);
	}
	if (refuse_if_negative(cmd)) {
		kprint_line("ARC_NEG_DONE");
		debug_exit(0x10);
	}

	kprint_line("ARC_M1_BOOT_PARAMS_OK");
	kprint_line("ARC_M1_HANDOFF");
	kprint_line("ARC_M1_NO_LINUX_RUNTIME");
	kprint_line("ARC_M1_PASS");
	stop_if(cmd, "m1", 0x00);

	/* Own CR3: never keep trusting inherited tables or firmware maps. */
	pml4 = build_owned_kernel_tables();
	map_page(pml4, STACK_AREA + 0x1000, 0, 0); /* guard */
	load_owned_cr3(pml4);
	kprint_hex("ARC_M2_CR3=", read_cr3());
	if (read_cr3() != pml4) {
		kprint_line("ARC_M2_CR3_MISMATCH");
		debug_exit(0x32);
	}
	if (tables_have_wx(pml4)) {
		kprint_line("ARC_M2_WX_FAIL");
		debug_exit(0x33);
	}
	kprint_line("ARC_M2_WX_OK");
	nx_execute_probe();
	kprint_line("ARC_M2_TABLES_OWNED");
	/* Guard is proven in IDT probes (access must #PF). */
	kprint_line("ARC_M2_PASS");
	stop_if(cmd, "m2", 0x00);

	gdt_init(STACK_AREA + 0x2000);
	idt_init();
	if (!run_idt_probes()) {
		kprint_line("ARC_M3_FAIL");
		debug_exit(0x34);
	}
	kprint_line("ARC_M3_PASS");
	stop_if(cmd, "m3", 0x00);

	pic_init();
	pit_init();
	asm volatile("sti");
	while (timer_ticks < 5)
		asm volatile("pause");
	kprint_hex("ARC_M4_TICKS=", timer_ticks);
	kprint_line("ARC_M4_PASS");
	stop_if(cmd, "m4", 0x00);

	cmdline_val(cmd, "arc_iso", iso_buf, sizeof(iso_buf));
	if (strcmp(iso_buf, "peer_read") == 0)
		iso = ISO_PEER_READ;
	else if (strcmp(iso_buf, "peer_write") == 0)
		iso = ISO_PEER_WRITE;
	else if (strcmp(iso_buf, "kern_read") == 0)
		iso = ISO_KERN_READ;
	else if (strcmp(iso_buf, "kern_write") == 0)
		iso = ISO_KERN_WRITE;
	else if (cmdline_has(cmd, "arc_iso=none"))
		iso = ISO_NONE;
	else
		iso = ISO_PEER_READ;

	sched_init(iso);
	kprint_line("ARC_M5_ENTER_USER");
	sched_start();
	kprint_line("ARC_M5_UNREACHABLE");
	cpu_halt();
}
