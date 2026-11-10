# Public honesty constraints

Publication date: 2026-11-10 (America/Los_Angeles).
Package: `linuxboot-20261110/`
Examiner receipt id: `ARC-LINUXBOOT-QEMU-20261110`

## What this repository is

A rights-clean publication of an original ARC freestanding x86-64 kernel, an
original Linux/x86 boot-protocol adapter, pinned toolchain and source hashes,
and box-QEMU examiner evidence from 2026-11-10.

The examiner receipt `linuxboot-20261110/RECEIPT.json` (sha256
`8a87f41efa8a8ae3d6fcf7d5139603f85519cf77069f602d3021382e19b6c9c7`) records
box-QEMU milestone results, including a two-directory rebuild match for:

- `build/arc-bzImage` sha256 `32f5b31615c1f996ac122d96f2a684b3e2ce4bbbe8fb40d304884af633a4357b`
- `build/arc-kernel.bin` sha256 `cd70c8ad97ad17dfe62a51d9397e3e48f1cbda023d439a0bb6fba3c44a8f47e7`
- `build/lretq-loader.elf` sha256 `fd23a3b3e0f125c5b66a7c6d2619861e395ef29777345aeefb52717063246b46`

Those results are **QEMU-only examiner evidence**, produced on the research
box. They are not an independent public acceptance of freestanding N1
guest-execution.

`lretq-loader.elf` is a Multiboot test vehicle used to perform a published
Linux-protocol handoff in QEMU. It is not a Linux runtime after handoff and
not a PS4 loader.

## What this repository is not

- Not a physical PlayStation 4 boot, and not a claim that ARC has booted
  natively on any PS4.
- Not firmware, and not authorization to flash firmware or modify console
  internal storage.
- Not a claim that this image, a particular PS4 CUH/board revision, a
  community loader, and firmware 14.00 interoperate. That remains a bench
  result or it is not claimed.
- Not a claim that a Linux process is a native ARC kernel.
- Not a finished operating system, game, or product.
- Not public N1 acceptance. Freestanding N1 still needs independent
  guest-execution acceptance before it may be stated as a public claim.
- Not a merge or republication of private campaign handoff PR #229, or of
  private kernel-candidate PRs #231–#235, or of any other existing pull
  request on `arc-open-governance/arc-open-governance`.

## How to talk about the evidence

Allowed: "box-QEMU examiner evidence recorded in RECEIPT.json; rebuild and
re-run in QEMU to examine it."

Not allowed: "ARC-1 boots on a PS4," "N1 is publicly accepted," or "this Linux
process is the native kernel."
