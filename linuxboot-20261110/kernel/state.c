#include <arc/proto.h>

u64 boot_params_phys = 0;
u8 entry_kind = 0;
u64 inherited_cr3 = 0;
struct gdtr inherited_gdtr = { 0, 0 };
u64 owned_cr3 = 0;
volatile u64 timer_ticks = 0;
volatile u32 need_resched = 0;
u32 iso_requested = ISO_NONE;
