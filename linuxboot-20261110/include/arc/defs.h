/* SPDX-License-Identifier: Apache-2.0
 * Original ARC code. Not derived from Linux kernel sources.
 * Architectural constants follow the Intel SDM and the published
 * Linux/x86 boot protocol field names (Documentation/arch/x86/boot.rst).
 */
#ifndef ARC_DEFS_H
#define ARC_DEFS_H

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long long u64;
typedef signed int i32;
typedef unsigned long size_t;
#ifdef __i386__
typedef unsigned long uintptr_t;
#else
typedef u64 uintptr_t;
#endif

#define NULL ((void *)0)

#define KERNEL_PHYS          0x0000000001000000ULL
#define EARLY_PT_PHYS        0x0000000001100000ULL
#define PT_POOL_PHYS         0x0000000001120000ULL
#define PT_POOL_SIZE         0x00000000000E0000ULL
#define STACK_AREA           0x0000000001200000ULL
#define WORKER_A_PHYS        0x0000000000400000ULL
#define WORKER_B_PHYS        0x0000000000410000ULL

#define USER_TEXT_VA         0x0000000000400000ULL
#define USER_GUARD1_VA       0x0000000000401000ULL
#define USER_DATA_VA         0x0000000000402000ULL
#define USER_GUARD2_VA       0x0000000000403000ULL
#define USER_STACK_VA        0x0000000000404000ULL
#define USER_STACK_TOP       0x0000000000405000ULL
#define USER_PEER_VA         0x0000000000700000ULL

#define PAGE_SIZE            4096ULL
#define PAGE_MASK            (~(PAGE_SIZE - 1ULL))

#define PTE_P                (1ULL << 0)
#define PTE_W                (1ULL << 1)
#define PTE_U                (1ULL << 2)
#define PTE_PWT              (1ULL << 3)
#define PTE_PCD              (1ULL << 4)
#define PTE_A                (1ULL << 5)
#define PTE_D                (1ULL << 6)
#define PTE_PS               (1ULL << 7)
#define PTE_G                (1ULL << 8)
#define PTE_NX               (1ULL << 63)

#define KERNEL_RX            (PTE_P)
#define KERNEL_RO            (PTE_P | PTE_NX)
#define KERNEL_RW            (PTE_P | PTE_W | PTE_NX)
#define USER_RX              (PTE_P | PTE_U)
#define USER_RW              (PTE_P | PTE_U | PTE_W | PTE_NX)

#define E820_RAM             1U
#define E820_RESERVED        2U
#define E820_ACPI            3U
#define E820_NVS             4U

#define HDRS_MAGIC           0x53726448U /* "HdrS" */
#define BOOT_FLAG_MAGIC      0xAA55U
#define XLF_KERNEL_64        0x0001U
#define LOADED_HIGH          0x01U

#define KERNEL_CS            0x10U
#define KERNEL_DS            0x18U
#define USER32_CS            0x20U
#define USER_DS              0x28U
#define USER_CS              0x30U
#define TSS_SEL              0x40U

#define IST_DF               1
#define IST_PF               2
#define IST_GP               3
#define IST_DE               4
#define IST_UD               5

#define VEC_DE               0
#define VEC_UD               6
#define VEC_DF               8
#define VEC_GP               13
#define VEC_PF               14
#define VEC_IRQ0             32
#define VEC_SYSCALL80        0x80

#define SYS_NOTE             0ULL
#define SYS_TICK             1ULL
#define SYS_EXIT             2ULL

#define ISO_NONE             0
#define ISO_PEER_READ        1
#define ISO_PEER_WRITE       2
#define ISO_KERN_READ        3
#define ISO_KERN_WRITE       4

#define COM1                 0x3F8
#define DEBUG_EXIT_PORT      0xF4

static inline void outb(u16 port, u8 val)
{
	asm volatile("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline u8 inb(u16 port)
{
	u8 v;
	asm volatile("inb %1, %0" : "=a"(v) : "Nd"(port));
	return v;
}

static inline u64 read_cr0(void)
{
	u64 v;
	asm volatile("mov %%cr0, %0" : "=r"(v));
	return v;
}

static inline u64 read_cr2(void)
{
	u64 v;
	asm volatile("mov %%cr2, %0" : "=r"(v));
	return v;
}

static inline u64 read_cr3(void)
{
	u64 v;
	asm volatile("mov %%cr3, %0" : "=r"(v));
	return v;
}

static inline void write_cr3(u64 v)
{
	asm volatile("mov %0, %%cr3" : : "r"(v) : "memory");
}

static inline u64 read_cr4(void)
{
	u64 v;
	asm volatile("mov %%cr4, %0" : "=r"(v));
	return v;
}

static inline u64 rdmsr(u32 msr)
{
	u32 lo, hi;
	asm volatile("rdmsr" : "=a"(lo), "=d"(hi) : "c"(msr));
	return ((u64)hi << 32) | lo;
}

static inline void wrmsr(u32 msr, u64 val)
{
	u32 lo = (u32)val;
	u32 hi = (u32)(val >> 32);
	asm volatile("wrmsr" : : "c"(msr), "a"(lo), "d"(hi));
}

static inline void cpu_halt(void)
{
	for (;;)
		asm volatile("cli; hlt");
}

static inline void debug_exit(u8 code)
{
	outb(DEBUG_EXIT_PORT, code);
	cpu_halt();
}

static inline void *memcpy(void *dst, const void *src, size_t n)
{
	u8 *d = dst;
	const u8 *s = src;
	while (n--)
		*d++ = *s++;
	return dst;
}

static inline void *memset(void *dst, int c, size_t n)
{
	u8 *d = dst;
	while (n--)
		*d++ = (u8)c;
	return dst;
}

static inline size_t strlen(const char *s)
{
	size_t n = 0;
	while (s[n])
		n++;
	return n;
}

static inline int memcmp(const void *a, const void *b, size_t n)
{
	const u8 *x = a, *y = b;
	while (n--) {
		if (*x != *y)
			return (int)*x - (int)*y;
		x++;
		y++;
	}
	return 0;
}

static inline int strcmp(const char *a, const char *b)
{
	while (*a && *a == *b) {
		a++;
		b++;
	}
	return (int)(u8)*a - (int)(u8)*b;
}

#endif
