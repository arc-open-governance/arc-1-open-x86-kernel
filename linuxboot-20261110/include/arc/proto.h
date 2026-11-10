#ifndef ARC_PROTO_H
#define ARC_PROTO_H

#include <arc/defs.h>

struct e820_entry {
	u64 addr;
	u64 size;
	u32 type;
} __attribute__((packed));

struct setup_header_view {
	u8 setup_sects;
	u16 root_flags;
	u32 syssize;
	u16 ram_size;
	u16 vid_mode;
	u16 root_dev;
	u16 boot_flag;
	u16 jump;
	u32 header;
	u16 version;
	u32 realmode_swtch;
	u16 start_sys_seg;
	u16 kernel_version;
	u8 type_of_loader;
	u8 loadflags;
	u16 setup_move_size;
	u32 code32_start;
	u32 ramdisk_image;
	u32 ramdisk_size;
	u32 bootsect_kludge;
	u16 heap_end_ptr;
	u8 ext_loader_ver;
	u8 ext_loader_type;
	u32 cmd_line_ptr;
	u32 initrd_addr_max;
	u32 kernel_alignment;
	u8 relocatable_kernel;
	u8 min_alignment;
	u16 xloadflags;
	u32 cmdline_size;
	u32 hardware_subarch;
	u64 hardware_subarch_data;
	u32 payload_offset;
	u32 payload_length;
	u64 setup_data;
	u64 pref_address;
	u32 init_size;
	u32 handover_offset;
	u32 kernel_info_offset;
} __attribute__((packed));

struct gdtr {
	u16 limit;
	u64 base;
} __attribute__((packed));

struct idtr {
	u16 limit;
	u64 base;
} __attribute__((packed));

struct interrupt_frame {
	u64 r15, r14, r13, r12, r11, r10, r9, r8;
	u64 rdi, rsi, rbp, rbx, rdx, rcx, rax;
	u64 vec, err;
	u64 rip, cs, rflags, rsp, ss;
};

struct tss64 {
	u32 reserved0;
	u64 rsp0;
	u64 rsp1;
	u64 rsp2;
	u64 reserved1;
	u64 ist[7];
	u64 reserved2;
	u16 reserved3;
	u16 iomap_base;
} __attribute__((packed));

struct task {
	u64 kstack_top;
	u64 user_rsp;
	u64 user_rip;
	u64 user_rflags;
	u64 cr3;
	u64 rax, rbx, rcx, rdx, rsi, rdi, rbp;
	u64 r8, r9, r10, r11, r12, r13, r14, r15;
	u32 id;
	u32 state; /* 0 unused, 1 ready, 2 running, 3 killed */
	u32 ticks;
	u32 kill_reason;
};

enum task_state {
	TASK_UNUSED = 0,
	TASK_READY = 1,
	TASK_RUNNING = 2,
	TASK_KILLED = 3
};

extern u64 boot_params_phys;
extern u8 entry_kind;
extern u64 inherited_cr3;
extern struct gdtr inherited_gdtr;
extern u8 kernel_bss_start[];
extern u8 kernel_bss_end[];
extern u8 kernel_text_start[];
extern u8 kernel_text_end[];
extern u8 kernel_rodata_start[];
extern u8 kernel_rodata_end[];
extern u8 kernel_data_start[];
extern u8 kernel_data_end[];
extern u8 worker_blob_a[];
extern u8 worker_blob_a_end[];
extern u8 worker_blob_b[];
extern u8 worker_blob_b_end[];

void serial_init(void);
void serial_putc(char c);
void serial_puts(const char *s);
void serial_hex(u64 v);
void kprint(const char *s);
void kprint_hex(const char *label, u64 v);
void kprint_line(const char *s);

void kmain(void);

u64 pt_alloc_page(void);
void map_page(u64 pml4, u64 va, u64 pa, u64 flags);
u64 lookup_page(u64 pml4, u64 va, u64 *pte_out);
u64 build_owned_kernel_tables(void);
int tables_have_wx(u64 pml4);
void load_owned_cr3(u64 pml4);

void gdt_init(u64 tss_rsp0);
void idt_init(void);
void tss_set_rsp0(u64 rsp0);
void tss_set_ist(u32 ist, u64 top);
u64 tss_get_ist(u32 ist);
int run_idt_probes(void);

void pit_init(void);
void pic_init(void);

void sched_init(u32 iso_mode);
void sched_start(void);
void sched_resume_other(struct interrupt_frame *f);
u64 syscall_c(u64 num, u64 arg0, u64 urip, u64 ursp, u64 rflags);
void startup_32(void);
void startup_64(void);
void sched_on_irq(struct interrupt_frame *f);
void syscall_dispatch(struct interrupt_frame *f);
void task_kill(struct task *t, const char *why, u64 cr2);
struct task *current_task(void);

int parse_boot_params(u64 bp_phys, const char **cmdline_out);
int cmdline_has(const char *cmd, const char *key);
const char *cmdline_val(const char *cmd, const char *key, char *buf, size_t n);
int refuse_if_negative(const char *cmd);
int validate_boot_params(void);
int live_e820_conflicts_fw101(void);
void dump_live_e820(void);

int verify_inherited_64(void);

extern volatile u64 timer_ticks;
extern volatile u32 need_resched;
extern u64 owned_cr3;
extern u32 iso_requested;

#endif
