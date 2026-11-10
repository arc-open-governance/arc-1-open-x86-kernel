#include <arc/proto.h>

static u64 pt_next;

u64 pt_alloc_page(void)
{
	u64 p;

	if (!pt_next)
		pt_next = PT_POOL_PHYS;
	if (pt_next + PAGE_SIZE > PT_POOL_PHYS + PT_POOL_SIZE) {
		kprint_line("ARC_MM_POOL_EXHAUSTED");
		cpu_halt();
	}
	p = pt_next;
	pt_next += PAGE_SIZE;
	memset((void *)(uintptr_t)p, 0, PAGE_SIZE);
	return p;
}

void map_page(u64 pml4_phys, u64 va, u64 pa, u64 flags)
{
	u64 *t = (u64 *)(uintptr_t)pml4_phys;
	u32 i4 = (va >> 39) & 0x1FF;
	u32 i3 = (va >> 30) & 0x1FF;
	u32 i2 = (va >> 21) & 0x1FF;
	u32 i1 = (va >> 12) & 0x1FF;
	u64 e, nxt;

	e = t[i4];
	if (!(e & PTE_P)) {
		nxt = pt_alloc_page();
		t[i4] = nxt | PTE_P | PTE_W | (flags & PTE_U);
	} else {
		t[i4] |= (flags & PTE_U);
	}
	t = (u64 *)(uintptr_t)(t[i4] & 0x000FFFFFFFFFF000ULL);
	e = t[i3];
	if (!(e & PTE_P)) {
		nxt = pt_alloc_page();
		t[i3] = nxt | PTE_P | PTE_W | (flags & PTE_U);
	} else {
		t[i3] |= (flags & PTE_U);
	}
	t = (u64 *)(uintptr_t)(t[i3] & 0x000FFFFFFFFFF000ULL);
	e = t[i2];
	if (!(e & PTE_P)) {
		nxt = pt_alloc_page();
		t[i2] = nxt | PTE_P | PTE_W | (flags & PTE_U);
	} else {
		t[i2] |= (flags & PTE_U);
	}
	t = (u64 *)(uintptr_t)(t[i2] & 0x000FFFFFFFFFF000ULL);
	t[i1] = (pa & 0x000FFFFFFFFFF000ULL) | flags;
}

u64 lookup_page(u64 pml4_phys, u64 va, u64 *pte_out)
{
	u64 *t = (u64 *)(uintptr_t)pml4_phys;
	u32 i4 = (va >> 39) & 0x1FF;
	u32 i3 = (va >> 30) & 0x1FF;
	u32 i2 = (va >> 21) & 0x1FF;
	u32 i1 = (va >> 12) & 0x1FF;
	u64 e;

	if (pte_out)
		*pte_out = 0;
	e = t[i4];
	if (!(e & PTE_P))
		return 0;
	t = (u64 *)(uintptr_t)(e & 0x000FFFFFFFFFF000ULL);
	e = t[i3];
	if (!(e & PTE_P))
		return 0;
	t = (u64 *)(uintptr_t)(e & 0x000FFFFFFFFFF000ULL);
	e = t[i2];
	if (!(e & PTE_P))
		return 0;
	t = (u64 *)(uintptr_t)(e & 0x000FFFFFFFFFF000ULL);
	e = t[i1];
	if (pte_out)
		*pte_out = e;
	if (!(e & PTE_P))
		return 0;
	return (e & 0x000FFFFFFFFFF000ULL) | (va & 0xFFF);
}

static void map_range(u64 pml4, u64 va, u64 pa, u64 len, u64 flags)
{
	u64 off;

	for (off = 0; off < len; off += PAGE_SIZE)
		map_page(pml4, va + off, pa + off, flags);
}

u64 build_owned_kernel_tables(void)
{
	u64 pml4 = pt_alloc_page();
	u64 addr;
	u64 text_s = (u64)(uintptr_t)kernel_text_start;
	u64 text_e = (u64)(uintptr_t)kernel_text_end;
	u64 ro_s = (u64)(uintptr_t)kernel_rodata_start;
	u64 ro_e = (u64)(uintptr_t)kernel_rodata_end;
	u64 da_s = (u64)(uintptr_t)kernel_data_start;
	u64 bss_e = (u64)(uintptr_t)kernel_bss_end;

	text_s &= PAGE_MASK;
	ro_s &= PAGE_MASK;
	da_s &= PAGE_MASK;
	text_e = (text_e + 0xFFF) & PAGE_MASK;
	ro_e = (ro_e + 0xFFF) & PAGE_MASK;
	bss_e = (bss_e + 0xFFF) & PAGE_MASK;

	/* Broad identity window, kernel-only, NX, so boot_params stay reachable.
	 * W^X is then applied on top for the kernel image pages.
	 */
	for (addr = 0; addr < 0x02000000ULL; addr += PAGE_SIZE)
		map_page(pml4, addr, addr, KERNEL_RW);

	map_range(pml4, text_s, text_s, text_e - text_s, KERNEL_RX);
	if (ro_e > ro_s)
		map_range(pml4, ro_s, ro_s, ro_e - ro_s, KERNEL_RO);
	if (bss_e > da_s)
		map_range(pml4, da_s, da_s, bss_e - da_s, KERNEL_RW);

	/* Page-table pool and stacks: RW + NX */
	map_range(pml4, PT_POOL_PHYS, PT_POOL_PHYS, PT_POOL_SIZE, KERNEL_RW);
	map_range(pml4, STACK_AREA, STACK_AREA, 0x20000, KERNEL_RW);
	return pml4;
}

int tables_have_wx(u64 pml4_phys)
{
	/* Scan kernel image leaves for W and executable (NX clear). */
	u64 va;
	u64 start = (u64)(uintptr_t)kernel_text_start & PAGE_MASK;
	u64 end = ((u64)(uintptr_t)kernel_bss_end + 0xFFF) & PAGE_MASK;
	int wx = 0;

	for (va = start; va < end; va += PAGE_SIZE) {
		u64 pte = 0;

		lookup_page(pml4_phys, va, &pte);
		if ((pte & PTE_P) && (pte & PTE_W) && !(pte & PTE_NX)) {
			kprint_hex("ARC_M2_WX_PAGE=", va);
			wx = 1;
		}
	}
	return wx;
}

void load_owned_cr3(u64 pml4)
{
	owned_cr3 = pml4;
	write_cr3(pml4);
}
