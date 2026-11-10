#!/usr/bin/env python3
"""Build a Linux/x86 boot-protocol bzImage wrapper around a PM flat binary."""
import argparse
import struct


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("payload")
    ap.add_argument("output")
    ap.add_argument("--code32-start", type=lambda x: int(x, 0), required=True)
    ap.add_argument("--pref-address", type=lambda x: int(x, 0), required=True)
    ap.add_argument("--version-string", default="ARC-freestanding-0.1")
    ap.add_argument("--setup16", default=None)
    args = ap.parse_args()

    payload = open(args.payload, "rb").read()
    setup_sects = 7
    setup = bytearray((setup_sects + 1) * 512)
    setup[0x1F1] = setup_sects
    setup[0x1F4:0x1F8] = struct.pack("<I", (len(payload) + 15) // 16)
    setup[0x1FE:0x200] = struct.pack("<H", 0xAA55)
    setup[0x200] = 0xEB
    setup[0x201] = 0x70
    stub_at = 0x280
    if args.setup16:
        blob = open(args.setup16, "rb").read()
        if len(blob) > stub_at and blob[:stub_at] == b"\x00" * stub_at:
            stub = blob[stub_at:]
        else:
            stub = blob
        if stub_at + len(stub) > len(setup):
            raise SystemExit("setup16 stub does not fit in setup")
        setup[stub_at : stub_at + len(stub)] = stub
        setup[0x200] = 0xEB
        setup[0x201] = stub_at - 0x202
    setup[0x202:0x206] = b"HdrS"
    setup[0x206:0x208] = struct.pack("<H", 0x020F)
    setup[0x20C:0x20E] = struct.pack("<H", 0x1000)
    ver_off = 0x400
    vs = args.version_string.encode() + b"\0"
    setup[ver_off : ver_off + len(vs)] = vs
    setup[0x20E:0x210] = struct.pack("<H", ver_off - 0x200)
    setup[0x211] = 0x01  # LOADED_HIGH
    setup[0x214:0x218] = struct.pack("<I", args.code32_start)
    setup[0x22C:0x230] = struct.pack("<I", 0x7FFFFFFF)
    setup[0x230:0x234] = struct.pack("<I", 0x200000)
    setup[0x234] = 0  # not relocatable
    setup[0x235] = 21
    setup[0x236:0x238] = struct.pack("<H", 0x0001)  # XLF_KERNEL_64
    setup[0x238:0x23C] = struct.pack("<I", 2048)
    setup[0x258:0x260] = struct.pack("<Q", args.pref_address)
    init_size = (len(payload) + 0x10000 + 0xFFF) & ~0xFFF
    setup[0x260:0x264] = struct.pack("<I", init_size)

    open(args.output, "wb").write(bytes(setup) + payload)


if __name__ == "__main__":
    main()
