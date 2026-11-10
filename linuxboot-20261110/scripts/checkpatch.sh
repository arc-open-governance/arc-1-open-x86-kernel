#!/bin/bash
# Lightweight checkpatch-like hygiene for original ARC sources.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
bad=0
while IFS= read -r -d '' f; do
  if grep -n $'[\t]$' "$f" >/dev/null 2>&1; then
    echo "TAB_OR_TRAIL $f"
  fi
  if grep -n '[[:space:]]$' "$f" >/dev/null; then
    echo "TRAILING_WS $f"
    bad=1
  fi
  # Refuse accidentally pasted identifiers from studied GPL/BSD files.
  if grep -nE 'jmp_to_linux|prepare_boot_params|bp_add_smap_entry|PA_TO_DM|nix_info|secondary_startup_64|early_idt_handler_array|purgatory_start' "$f"; then
    echo "FORBIDDEN_IDENT $f"
    bad=1
  fi
  awk 'length>120 {print FILENAME":"NR": long line"; bad=1}' bad=0 "$f" | grep . && bad=1 || true
done < <(find "$root" -type f \( -name '*.c' -o -name '*.h' -o -name '*.S' -o -name '*.py' -o -name '*.ld' \) ! -path '*/build/*' -print0)
if [[ $bad -ne 0 ]]; then
  echo "CHECKPATCH_FAIL"
  exit 1
fi
echo "CHECKPATCH_OK"
