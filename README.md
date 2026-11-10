# ARC-1 open x86-64 freestanding kernel

Research package for an original ARC freestanding x86-64 kernel and an original
Linux-boot-protocol adapter. Examiner evidence is box-QEMU only.

**Read [PUBLIC-HONESTY.md](PUBLIC-HONESTY.md) before treating any result as a
public claim.**

This publication does **not** claim:

- a native ARC boot on a physical PlayStation 4
- public acceptance of freestanding N1 guest-execution
- that a Linux process is a native ARC kernel
- firmware flashing, or compatibility with any particular PS4 CUH or loader

## Package

The exact examiner tree is in [`linuxboot-20261110/`](linuxboot-20261110/).

Pinned examiner pins (2026-11-10, America/Los_Angeles):

- `linuxboot-20261110/RECEIPT.json` sha256 `8a87f41efa8a8ae3d6fcf7d5139603f85519cf77069f602d3021382e19b6c9c7`
- `linuxboot-20261110/build/arc-bzImage` sha256 `32f5b31615c1f996ac122d96f2a684b3e2ce4bbbe8fb40d304884af633a4357b`

The original package README (`linuxboot-20261110/README.md`) describes the
box-only research session that produced these bytes. Its "no GitHub writes"
line records that session; this repository is the later, separately authorized
publication of those bytes.

## Build and test

See `linuxboot-20261110/README.md` and `linuxboot-20261110/DESIGN.md`.

```
cd linuxboot-20261110
make
make test
```

Rebuilds can be hash-compared to `linuxboot-20261110/SHA256SUMS` and
`linuxboot-20261110/RECEIPT.json`.

## License

Apache License 2.0. See `LICENSE` and `NOTICE`.
