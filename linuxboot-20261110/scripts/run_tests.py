#!/usr/bin/env python3
"""kselftest-style TAP runner. Scores each milestone separately."""
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"
QEMU = os.environ.get("QEMU", "qemu-system-x86_64")
TIMEOUT = float(os.environ.get("ARC_QEMU_TIMEOUT", "8"))


def run_qemu(name, extra, timeout=TIMEOUT):
    log = BUILD / f"serial-{name}.txt"
    cmd = [
        QEMU,
        "-machine",
        "pc",
        "-cpu",
        "qemu64,+nx",
        "-m",
        "128",
        "-display",
        "none",
        "-no-reboot",
        "-serial",
        f"file:{log}",
        "-device",
        "isa-debug-exit,iobase=0xf4,iosize=0x04",
    ] + extra
    print("+", " ".join(cmd), flush=True)
    try:
        r = subprocess.run(cmd, timeout=timeout, capture_output=True)
        rc = r.returncode
    except subprocess.TimeoutExpired:
        rc = -9
    text = log.read_text(errors="replace") if log.exists() else ""
    (BUILD / f"qemu-{name}.rc").write_text(str(rc) + "\n")
    return rc, text


def has(text, marker):
    return marker in text


def write_tap(path, plan_name, cases):
    lines = ["TAP version 13", f"1..{len(cases)}"]
    passed = 0
    for i, (ok, title, detail) in enumerate(cases, 1):
        if ok:
            lines.append(f"ok {i} - {title}")
            passed += 1
        else:
            lines.append(f"not ok {i} - {title}")
            if detail:
                lines.append(f"  ---")
                lines.append(f"  detail: {detail!r}")
                lines.append(f"  ...")
    verdict = "PASS" if passed == len(cases) else "FAIL"
    lines.append(f"# {plan_name} {verdict} {passed}/{len(cases)}")
    path.write_text("\n".join(lines) + "\n")
    print(f"{plan_name}: {verdict} ({passed}/{len(cases)}) -> {path}")
    return verdict


def main():
    BUILD.mkdir(exist_ok=True)
    kernel = BUILD / "arc-bzImage"
    loader = BUILD / "lretq-loader.elf"
    if not kernel.exists() or not loader.exists():
        print("missing images; run make first", file=sys.stderr)
        return 2

    # --- M1 32-bit ---
    _, s32 = run_qemu(
        "m1-32",
        [
            "-kernel",
            str(loader),
            "-initrd",
            str(kernel),
            "-append",
            "arc_loader=entry32 arc_stop=m1",
        ],
    )
    m1_32_cases = [
        (has(s32, "ARC_M1_START"), "serial start", "missing ARC_M1_START"),
        (has(s32, "ARC_M1_ENTRY32"), "32-bit entry", s32[-400:]),
        (has(s32, "ARC_M1_BOOT_PARAMS_OK"), "boot_params ok", s32[-400:]),
        (has(s32, "ARC_M1_HANDOFF"), "handoff marker", s32[-400:]),
        (has(s32, "ARC_M1_NO_LINUX_RUNTIME"), "no linux runtime", s32[-400:]),
        (has(s32, "ARC_M1_PASS"), "m1 pass marker", s32[-400:]),
    ]
    v_m1_32 = write_tap(BUILD / "results-m1-32.tap", "M1_32", m1_32_cases)

    # --- M1 64-bit via lretq loader ---
    _, s64 = run_qemu(
        "m1-64",
        [
            "-kernel",
            str(loader),
            "-initrd",
            str(kernel),
            "-append",
            "arc_stop=m1",
        ],
    )
    m1_64_cases = [
        (has(s64, "ARC_LOADER_LRETQ"), "loader lretq", s64[-500:]),
        (has(s64, "ARC_M1_ENTRY64"), "64-bit entry", s64[-500:]),
        (has(s64, "ARC_M1_IDENTITY_OK"), "identity map verified", s64[-500:]),
        (has(s64, "ARC_M1_INHERITED_STATE_CHECKED"), "inherited CR3/GDT checked", s64[-500:]),
        (has(s64, "ARC_M1_HANDOFF"), "handoff marker", s64[-500:]),
        (has(s64, "ARC_M1_NO_LINUX_RUNTIME"), "no linux runtime", s64[-500:]),
        (has(s64, "ARC_M1_PASS"), "m1 pass marker", s64[-500:]),
    ]
    v_m1_64 = write_tap(BUILD / "results-m1-64.tap", "M1_64", m1_64_cases)

    # Combined base: both entry paths. Later failures must not rewrite this.
    v_m1 = "PASS" if v_m1_32 == "PASS" and v_m1_64 == "PASS" else "FAIL"
    (BUILD / "RESULT-M1.txt").write_text(v_m1 + "\n")

    # --- negatives ---
    bad = BUILD / "arc-bzImage.badhdr"
    data = bytearray(kernel.read_bytes())
    data[0x202:0x206] = b"XXXX"
    bad.write_bytes(data)
    _, sbad = run_qemu(
        "neg-badhdr",
        ["-kernel", str(bad), "-append", "arc_stop=m1"],
        timeout=4,
    )
    _, smagic = run_qemu(
        "neg-badmagic",
        [
            "-kernel",
            str(loader),
            "-initrd",
            str(kernel),
            "-append",
            "arc_loader=entry32 arc_neg=bad_magic",
        ],
    )
    _, sover = run_qemu(
        "neg-overlap",
        [
            "-kernel",
            str(loader),
            "-initrd",
            str(kernel),
            "-append",
            "arc_loader=entry32 arc_neg=overlap",
        ],
    )
    _, sfw32 = run_qemu(
        "neg-fw101-32",
        [
            "-kernel",
            str(loader),
            "-initrd",
            str(kernel),
            "-append",
            "arc_loader=entry32 arc_neg=fw101_e820",
        ],
    )
    _, sfw64 = run_qemu(
        "neg-fw101-64",
        [
            "-kernel",
            str(loader),
            "-initrd",
            str(kernel),
            "-append",
            "arc_neg=fw101_e820",
        ],
    )

    def run_neg(name, append, entry32=True):
        extra = [
            "-kernel",
            str(loader),
            "-initrd",
            str(kernel),
            "-append",
            (("arc_loader=entry32 " if entry32 else "") + append),
        ]
        return run_qemu(name, extra)

    _, ssent = run_neg("neg-dirty-sentinel", "arc_neg=dirty_sentinel")
    _, szero = run_neg("neg-e820-zero", "arc_neg=e820_zero")
    _, sovf = run_neg("neg-e820-overflow", "arc_neg=e820_overflow")
    _, swrap = run_neg("neg-e820-wrap", "arc_neg=e820_wrap")
    _, sknr = run_neg("neg-kern-not-ram", "arc_neg=kern_not_ram")
    _, strunc = run_neg("neg-trunc-setup", "arc_neg=trunc_setup")
    _, snopg = run_neg("neg-entry64-nopg", "arc_loader=entry64_nopg", entry32=False)
    _, snoid = run_neg("neg-entry64-noident", "arc_loader=noident", entry32=False)

    def refused(text, marker):
        return has(text, marker) and not has(text, "ARC_M1_PASS")

    neg_cases = [
        (
            (not has(sbad, "ARC_M1_HANDOFF")) and (not has(sbad, "ARC_M1_PASS")),
            "corrupt HdrS does not hand off",
            sbad[-300:],
        ),
        (
            has(smagic, "ARC_NEG_BAD_HEADER_REFUSED") and not has(smagic, "ARC_M1_PASS"),
            "cmdline bad_magic refused",
            smagic[-300:],
        ),
        (
            has(sover, "ARC_NEG_OVERLAP_REFUSED") and not has(sover, "ARC_M1_PASS"),
            "synthetic overlap refused",
            sover[-300:],
        ),
        (
            has(sfw32, "ARC_NEG_FW101_E820_CONFLICT_REFUSED")
            and not has(sfw32, "ARC_M1_PASS"),
            "fw-1.01 stale e820 conflicts on 32-bit path",
            sfw32[-400:],
        ),
        (
            has(sfw64, "ARC_NEG_FW101_E820_CONFLICT_REFUSED")
            and not has(sfw64, "ARC_M1_PASS"),
            "fw-1.01 stale e820 conflicts on 64-bit path",
            sfw64[-400:],
        ),
        (refused(ssent, "ARC_NEG_DIRTY_SENTINEL_REFUSED"),
         "dirty sentinel refused", ssent[-400:]),
        (refused(szero, "ARC_NEG_E820_ZERO_REFUSED"),
         "e820 count of zero refused", szero[-400:]),
        (refused(sovf, "ARC_NEG_E820_OVERFLOW_REFUSED"),
         "e820 count overflow refused", sovf[-400:]),
        (refused(swrap, "ARC_NEG_E820_WRAP_REFUSED"),
         "wrapping e820 entry refused", swrap[-400:]),
        (refused(sknr, "ARC_NEG_KERN_NOT_RAM_REFUSED"),
         "kernel load range not in usable RAM refused", sknr[-400:]),
        (refused(strunc, "ARC_NEG_TRUNCATED_SETUP_REFUSED"),
         "truncated setup / setup_sects refused", strunc[-400:]),
        (refused(snopg, "ARC_NEG_ENTRY64_PAGING_OFF"),
         "64-bit entry with paging off refused", snopg[-400:]),
        (refused(snoid, "ARC_NEG_ENTRY64_NONIDENTITY"),
         "64-bit entry with non-identity CR3 refused", snoid[-400:]),
    ]
    v_neg = write_tap(BUILD / "results-neg.tap", "NEG", neg_cases)
    (BUILD / "RESULT-NEG.txt").write_text(v_neg + "\n")

    def later(name, append, markers):
        _, text = run_qemu(
            name,
            [
                "-kernel",
                str(loader),
                "-initrd",
                str(kernel),
                "-append",
                "arc_loader=entry32 " + append,
            ],
            timeout=10,
        )
        cases = [(has(text, "ARC_M1_PASS"), "base handoff still present", text[-200:])]
        for m in markers:
            cases.append((has(text, m), m, text[-500:]))
        return write_tap(BUILD / f"results-{name}.tap", name.upper(), cases), text

    v_m2, _ = later("m2", "arc_stop=m2", ["ARC_M2_WX_OK", "ARC_M2_NX_OK", "ARC_M2_PASS"])
    v_m3, t3 = later(
        "m3",
        "arc_stop=m3",
        ["ARC_M3_IDT_LOADED", "ARC_M3_UD_OK", "ARC_M3_DE_OK",
         "ARC_M3_GP_OK", "ARC_M3_PF_OK", "ARC_M3_DF_OK",
         "ARC_M2_GUARD_OK", "ARC_M3_PASS"],
    )
    v_m4, _ = later("m4", "arc_stop=m4", ["ARC_M4_TIMER_IRQ=", "ARC_M4_PASS"])

    def iso(name, mode, extra):
        _, text = run_qemu(
            name,
            [
                "-kernel",
                str(loader),
                "-initrd",
                str(kernel),
                "-append",
                f"arc_loader=entry32 arc_iso={mode}",
            ],
            timeout=12,
        )
        cases = [
            (has(text, "ARC_M1_PASS"), "base unaffected", text[-200:]),
            (has(text, "ARC_M5_WORKER_A"), "worker A scheduled", text[-500:]),
            (has(text, "ARC_M5_WORKER_B"), "worker B scheduled", text[-500:]),
            (has(text, "ARC_M5_KILLED_WORKER_A"), "offender killed", text[-500:]),
            (has(text, "ARC_M5_B_SURVIVED") or has(text, "ARC_M5_SURVIVOR_B"),
             "other worker survived", text[-500:]),
            (has(text, "ARC_M5_PASS"), "m5 pass", text[-500:]),
        ]
        for m in extra:
            cases.append((has(text, m), m, text[-300:]))
        return write_tap(BUILD / f"results-{name}.tap", name.upper(), cases)

    v_peer_r = iso("iso-peer-read", "peer_read", ["ARC_M5_ISO_CMD="])
    v_peer_w = iso("iso-peer-write", "peer_write", [])
    v_kr = iso("iso-kern-read", "kern_read", [])
    v_kw = iso("iso-kern-write", "kern_write", [])
    v_m5 = (
        "PASS"
        if all(v == "PASS" for v in (v_peer_r, v_peer_w, v_kr, v_kw))
        else "FAIL"
    )
    (BUILD / "RESULT-M2.txt").write_text(v_m2 + "\n")
    (BUILD / "RESULT-M3.txt").write_text(v_m3 + "\n")
    (BUILD / "RESULT-M4.txt").write_text(v_m4 + "\n")
    (BUILD / "RESULT-M5.txt").write_text(v_m5 + "\n")
    v_m3_df = "PASS" if has(t3, "ARC_M3_DF_OK") else "FAIL"

    # Independent Linux boot-protocol loader: QEMU linuxboot_dma / SeaBIOS
    # (the -kernel option ROM), not our Multiboot vehicle.
    def run_linuxboot(machine, name):
        log = BUILD / f"serial-{name}.txt"
        dc = BUILD / f"debugcon-{name}.txt"
        cmd = [
            QEMU,
            "-machine",
            machine,
            "-cpu",
            "qemu64,+nx",
            "-m",
            "128",
            "-display",
            "none",
            "-no-reboot",
            "-serial",
            f"file:{log}",
            "-debugcon",
            f"file:{dc}",
            "-device",
            "isa-debug-exit,iobase=0xf4,iosize=0x04",
            "-kernel",
            str(kernel),
            "-append",
            "arc_stop=m1",
        ]
        print("+", " ".join(cmd), flush=True)
        try:
            r = subprocess.run(cmd, timeout=10, capture_output=True)
            rc = r.returncode
            (BUILD / f"qemu-{name}.stderr").write_bytes(r.stderr or b"")
        except subprocess.TimeoutExpired:
            rc = -9
        text = log.read_text(errors="replace") if log.exists() else ""
        dctxt = dc.read_text(errors="replace") if dc.exists() else ""
        (BUILD / f"qemu-{name}.rc").write_text(str(rc) + "\n")
        return rc, text, dctxt

    notes = []
    lboot_cases = []
    for mach, nm in (("pc", "linuxboot-pc"), ("q35", "linuxboot-q35")):
        rc, text, dctxt = run_linuxboot(mach, nm)
        ok = has(text, "ARC_M1_PASS") and has(text, "ARC_M1_ENTRY32")
        detail = (
            f"rc={rc} serial_tail={text[-400:]!r} debugcon={dctxt[:80]!r}"
        )
        lboot_cases.append((ok, f"QEMU -kernel machine={mach}", detail))
        notes.append(f"{nm} rc={rc} pass={ok} debugcon={dctxt!r}")
        (BUILD / f"RESULT-{nm.upper()}.txt").write_text(
            ("PASS" if ok else "FAIL") + "\n" + detail + "\n"
        )
    v_lboot = write_tap(
        BUILD / "results-linuxboot-cross.tap", "LINUXBOOT_CROSS", lboot_cases
    )
    (BUILD / "RESULT-LINUXBOOT-CROSS.txt").write_text(
        v_lboot
        + "\n"
        + "\n".join(notes)
        + "\n"
        + "QEMU x86_load_linux always places a LOADED_HIGH protocol>=0x202 "
        + "protected-mode image at 0x100000 and linuxboot_dma far-jumps to "
        + "real-mode setup+0x200 (not startup_32/64). The 16-bit stub in "
        + "boot/setup16.S collects e820, enters protected mode, relocates "
        + "the image to code32_start (0x1000000), and jumps to startup_32.\n"
    )

    v_repro = "NOT_REACHED"
    repro_log = BUILD / "REPRO-TWO-DIR.txt"
    if repro_log.exists() and "REPRO_TWO_DIR=PASS" in repro_log.read_text():
        v_repro = "PASS"
    elif repro_log.exists():
        v_repro = "FAIL"
    v_tc = "PASS" if (ROOT / "TOOLCHAIN.json").exists() else "FAIL"
    v_src = "PASS" if (ROOT / "SOURCES.sha256").exists() else "FAIL"

    summary = [
        ("M1_BASE_32", v_m1_32),
        ("M1_BASE_64", v_m1_64),
        ("M1_BASE", v_m1),
        ("NEGATIVES", v_neg),
        ("NEG_DIRTY_SENTINEL", "PASS" if refused(ssent, "ARC_NEG_DIRTY_SENTINEL_REFUSED") else "FAIL"),
        ("NEG_E820_ZERO", "PASS" if refused(szero, "ARC_NEG_E820_ZERO_REFUSED") else "FAIL"),
        ("NEG_E820_OVERFLOW", "PASS" if refused(sovf, "ARC_NEG_E820_OVERFLOW_REFUSED") else "FAIL"),
        ("NEG_E820_WRAP", "PASS" if refused(swrap, "ARC_NEG_E820_WRAP_REFUSED") else "FAIL"),
        ("NEG_KERN_NOT_RAM", "PASS" if refused(sknr, "ARC_NEG_KERN_NOT_RAM_REFUSED") else "FAIL"),
        ("NEG_TRUNCATED_SETUP", "PASS" if refused(strunc, "ARC_NEG_TRUNCATED_SETUP_REFUSED") else "FAIL"),
        ("NEG_ENTRY64_PAGING_OFF", "PASS" if refused(snopg, "ARC_NEG_ENTRY64_PAGING_OFF") else "FAIL"),
        ("NEG_ENTRY64_NONIDENTITY", "PASS" if refused(snoid, "ARC_NEG_ENTRY64_NONIDENTITY") else "FAIL"),
        ("M2_PGT", v_m2),
        ("M3_IDT", v_m3),
        ("M3_DF", v_m3_df),
        ("M4_TIMER", v_m4),
        ("M5_SCHED_ISO", v_m5),
        ("LINUXBOOT_CROSS", v_lboot),
        ("REPRO_TWO_DIR", v_repro),
        ("TOOLCHAIN_JSON", v_tc),
        ("SOURCES_SHA256", v_src),
    ]
    print("==== MILESTONE SUMMARY ====")
    for n, v in summary:
        print(f"{n}: {v}")
    (BUILD / "RESULT-SUMMARY.txt").write_text(
        "\n".join(f"{n}={v}" for n, v in summary) + "\n"
    )
    # Do not let later failures change the recorded M1 result file.
    return 0


if __name__ == "__main__":
    sys.exit(main())
