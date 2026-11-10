#!/bin/bash
# Two clean SOURCE_DATE_EPOCH builds in fresh directories.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
export SOURCE_DATE_EPOCH="${SOURCE_DATE_EPOCH:-1762761600}"
export LC_ALL=C
export TZ=UTC
A=$(mktemp -d /tmp/arc-repro-a-XXXXXX)
B=$(mktemp -d /tmp/arc-repro-b-XXXXXX)
cleanup() { rm -rf "$A" "$B"; }
trap cleanup EXIT
mkdir -p "$ROOT/build"
echo "copying sources -> $A and $B"
tar -C "$ROOT" --exclude=build --exclude=.git --exclude='*.o' -cf - . \
  | tar -C "$A" -xf -
tar -C "$ROOT" --exclude=build --exclude=.git --exclude='*.o' -cf - . \
  | tar -C "$B" -xf -
echo "building A"
make -C "$A" -j"$(nproc)" all
echo "building B"
make -C "$B" -j"$(nproc)" all
OUT="$ROOT/build/REPRO-TWO-DIR.txt"
{
  echo "SOURCE_DATE_EPOCH=$SOURCE_DATE_EPOCH"
  echo "dir_a=$A"
  echo "dir_b=$B"
  mismatch=0
  for f in arc-bzImage arc-kernel.bin lretq-loader.elf; do
    ha=$(sha256sum "$A/build/$f" | awk '{print $1}')
    hb=$(sha256sum "$B/build/$f" | awk '{print $1}')
    echo "$f a=$ha"
    echo "$f b=$hb"
    if [ "$ha" = "$hb" ]; then
      echo "$f MATCH"
    else
      echo "$f MISMATCH"
      mismatch=1
    fi
  done
  if [ "$mismatch" -eq 0 ]; then
    echo "REPRO_TWO_DIR=PASS"
  else
    echo "REPRO_TWO_DIR=FAIL"
  fi
} | tee "$OUT"
if grep -q 'REPRO_TWO_DIR=FAIL' "$OUT"; then
  exit 1
fi
exit 0
