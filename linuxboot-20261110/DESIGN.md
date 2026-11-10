# ARC freestanding x86-64 kernel — design notes

Date: 2026-11-10 (America/Los_Angeles). Box-only QEMU research. No firmware
flash, no physical console work, no credentials, no GitHub writes.

This tree is original ARC code. Linux and fail0verflow/ps4-kexec were read as
references. No GPL (or project) source was copied into these files.

## Sources studied (read-only)

1. Linux/x86 boot protocol
   `https://docs.kernel.org/arch/x86/boot.html`
   (the published field list that used to live next to
   `Documentation/arch/x86/boot.rst` and `arch/x86/boot/header.S`).
   Used for: `HdrS` / `0xAA55`, `setup_sects`, `syssize`, `LOADED_HIGH`,
   `code32_start`, `pref_address`, `init_size`, `xloadflags` bit 0
   (`XLF_KERNEL_64`), command line pointer, e820 at `boot_params+0x1e8/0x2d0`,
   32-bit entry (`startup_32`, paging off, `%esi` = boot_params), and 64-bit
   entry (`startup_64` at load+0x200, paging on, `%rsi` = boot_params).

2. Linux early long-mode bring-up (`arch/x86/kernel/head_64.S`) — principles
   only: identity-map enough of low memory to fetch the next instruction,
   enable PAE / `EFER.LME` / `EFER.NXE` / `CR0.PG`+`WP`, then abandon the
   firmware tables. ARC rebuilds its own 4-level tables after handoff.

3. Linux IDT / trap style (`arch/x86/kernel/idt.c`, `traps.c`) — principles
   only: dedicated IST stacks for nested-fatal exceptions, interrupt gates,
   fail-closed unexpected kernel faults.

4. Linux kexec purgatory — principles only: do not keep trusting the previous
   kernel's CR3/GDT; stand up a tiny identity-mapped stub; transfer with
   explicit registers.

5. fail0verflow/ps4-kexec (public, read-only: `linux_thunk.S`, `linux_boot.c`)
   Hardware-intake fact: that loader enters at `startup_64` (load+0x200) via
   `lretq` with paging already on, not the 32-bit entry. It loads a fresh GDT
   (CS 0x10, DS 0x18), a low-memory CR3, puts boot_params in `%rsi`, and
   copies the protected-mode image to a PS4-specific physical address
   (0x6000000 in the studied revision). ARC does **not** assume that physical
   address; it honors `pref_address` / `code32_start` from its own header
   (0x1000000) so QEMU runs are deterministic.

   The same file labels a built-in e820 table "These values are from fw 1.01".
   That table is treated here as a **stale fixture**, not as truth. The live
   map is whatever the loader wrote into `boot_params`. A negative test
   (`arc_neg=fw101_e820`) compares the two and refuses when they conflict,
   which they do against the Multiboot/QEMU map this loader actually passes.

## Boot paths (both first-class)

- 32-bit: `startup_32` at the load address, paging off, `%esi` = boot_params.
  ARC builds an early 1 GiB identity map with 2 MiB pages, enters long mode
  itself, then continues. Marker: `ARC_M1_ENTRY32`.
- 64-bit: `startup_64` at load+0x200, paging already on, `%rsi` = boot_params.
  ARC verifies `CR0.PG`, inherited CR3 identity mapping of the entry point and
  boot_params, records GDTR, then **replaces** CR3 and GDT with ARC-owned
  tables. Marker: `ARC_M1_ENTRY64`. Header advertises `XLF_KERNEL_64`.

QEMU's SeaBIOS `linuxboot_dma` path did not execute this bzImage in this
environment (no early debug-port poke). Tests therefore launch a small
original 32-bit Multiboot vehicle (`lretq-loader.elf`) which then performs
the published Linux protocol handoff: `lretq` to `startup_64`, or a protected-
mode jump to `startup_32` when `arc_loader=entry32` is set. The vehicle is a
test adapter, not a Linux runtime and not a PS4 loader.

## Runtime after handoff

- No KASLR: fixed link address `0x1000000`, fixed physical layout.
- Owned 4-level page tables, W^X on the kernel image, NX on data, an explicit
  guard page used as a `#PF` probe.
- GDT/TSS with IST stacks for `#DE` `#UD` `#GP` `#PF` `#DF`.
- PIT IRQ0 (~100 Hz) plus a preemptive round-robin of two ring-3 workers,
  each with its own CR3. User entry via `iretq`; user calls via `syscall` /
  `sysret` (and `int 0x80` is installed).
- Isolation: the offending worker is killed on a user `#PF`; the other
  continues. Separate TAP runs for peer read/write and kernel read/write.

## What this is not

Not a PS4 native boot, not firmware, not physical execution, not KORE
admission, and not a claim that the owner's CUH/firmware match fw 1.01.

## Independent Linux-boot loader (QEMU `-kernel`)

QEMU's `x86_load_linux` (hw/i386/x86-common.c) always places a
`LOADED_HIGH` protocol>=0x202 protected-mode image at **0x100000**, not at
`pref_address` / `code32_start`. It does not implement the 64-bit boot
protocol. The option ROM `linuxboot_dma` then far-jumps to **real-mode
setup+0x200** (`CS = setup_seg+0x20`, `IP = 0`), never to `startup_32` or
`startup_64`.

That is why an earlier `-kernel` run produced empty serial: the short jump
at 0x200 landed in zeros, so SeaBIOS never reached ARC.

`boot/setup16.S` is an original 16-bit stub: a trampoline at 0x280 (the
2-byte `EB` jump cannot reach past the e820 table at 0x2D0) far-returns to
0xE00, collects INT 15h e820 into `boot_params`, enters protected mode,
relocates the PM image from 0x100000 to `code32_start` (0x1000000), and
jumps to `startup_32` with `%esi` = setup linear address. Cross-check
passes on `-machine pc` and `-machine q35`.

The 64-bit `lretq` path remains the Multiboot test vehicle, matching the
published `startup_64` contract (paging on, identity map, `%rsi`).
