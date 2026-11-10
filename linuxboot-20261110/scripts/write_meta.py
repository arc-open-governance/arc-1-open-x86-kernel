#!/usr/bin/env python3
"""Emit TOOLCHAIN.json (versions + binary sha256s) and SOURCES.sha256."""
import hashlib
import json
import os
import shutil
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SDE = os.environ.get("SOURCE_DATE_EPOCH", "1762761600")
SKIP_DIRS = {".git", "build", "__pycache__", ".mypy_cache"}
SOURCE_EXTS = {".c", ".S", ".h", ".ld", ".py", ".sh", ".md", ".json"}
SOURCE_NAMES = {"Makefile", "SOURCES.sha256"}


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def first_line(cmd):
    try:
        r = subprocess.run(cmd, capture_output=True, text=True, timeout=8)
        out = (r.stdout or "") + ("\n" + r.stderr if r.stderr else "")
        lines = [ln for ln in out.splitlines() if ln.strip()]
        return lines[0] if lines else ""
    except Exception as exc:
        return f"error:{exc}"


def tool_record(name, version_cmd):
    path = shutil.which(name)
    rec = {"path": path or "", "sha256": "", "version": ""}
    if path:
        rec["sha256"] = sha256_file(Path(path))
        rec["version"] = first_line(version_cmd)
    return rec


def main():
    tools = {
        "gcc": tool_record("gcc", ["gcc", "-dumpfullversion"]),
        "as": tool_record("as", ["as", "--version"]),
        "ld": tool_record("ld", ["ld", "--version"]),
        "objcopy": tool_record("objcopy", ["objcopy", "--version"]),
        "qemu-system-x86_64": tool_record(
            "qemu-system-x86_64", ["qemu-system-x86_64", "--version"]
        ),
        "python3": tool_record("python3", ["python3", "--version"]),
        "make": tool_record("make", ["make", "--version"]),
    }
    if tools["gcc"]["path"]:
        tools["gcc"]["machine"] = first_line(["gcc", "-dumpmachine"])
        tools["gcc"]["verbose_configured"] = first_line(["gcc", "-v"])
    doc = {"SOURCE_DATE_EPOCH": SDE, "tools": tools}
    text = json.dumps(doc, indent=2, sort_keys=True) + "\n"
    (ROOT / "TOOLCHAIN.json").write_text(text)
    (ROOT / "build").mkdir(exist_ok=True)
    (ROOT / "build" / "TOOLCHAIN.json").write_text(text)

    files = []
    for dirpath, dirnames, filenames in os.walk(ROOT):
        dirnames[:] = [d for d in sorted(dirnames) if d not in SKIP_DIRS]
        for fn in filenames:
            p = Path(dirpath) / fn
            if fn in SOURCE_NAMES or p.suffix in SOURCE_EXTS:
                if p.name == "TOOLCHAIN.json":
                    continue
                files.append(p.relative_to(ROOT).as_posix())
    files = sorted(set(files))
    lines = [f"{sha256_file(ROOT / rel)}  {rel}" for rel in files]
    src = "\n".join(lines) + "\n"
    (ROOT / "SOURCES.sha256").write_text(src)
    (ROOT / "build" / "SOURCES.sha256").write_text(src)
    print(f"TOOLCHAIN.json tools={len(tools)} SOURCES.sha256 files={len(files)}")


if __name__ == "__main__":
    main()
