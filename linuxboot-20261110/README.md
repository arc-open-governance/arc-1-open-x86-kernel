# ARC Linux-boot-protocol kernel (box QEMU)

Freestanding x86-64 ARC kernel plus an original protocol adapter. See
`DESIGN.md` for sources studied and what was deliberately not copied.

## Build and test

    make
    make test

Images: `build/arc-bzImage` (protocol payload) and `build/lretq-loader.elf`
(32-bit Multiboot test vehicle that performs `startup_32` or `startup_64`
handoff). Artifacts are hashed in `build/SHA256SUMS`.

Each milestone writes its own TAP file under `build/results-*.tap` and a
`build/RESULT-*.txt` verdict. Later failures do not rewrite `RESULT-M1.txt`.

## Markers

- Base: `ARC_M1_ENTRY32` / `ARC_M1_ENTRY64`, `ARC_M1_IDENTITY_OK`,
  `ARC_M1_HANDOFF`, `ARC_M1_NO_LINUX_RUNTIME`, `ARC_M1_PASS`
- Negatives: `ARC_NEG_BAD_HEADER_REFUSED`, `ARC_NEG_OVERLAP_REFUSED`,
  `ARC_NEG_FW101_E820_CONFLICT_REFUSED`
- Later: `ARC_M2_PASS`, `ARC_M3_PASS`, `ARC_M4_PASS`, `ARC_M5_PASS`

No GitHub writes, no firmware, no physical work, no credentials.
