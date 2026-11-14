#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp245-final.log"
: > "$LOG"

echo "=== bash -n ===" >> "$LOG"
for f in scripts/check-tree-coverage.sh scripts/qemu-cross-suite.sh; do
  bash -n "$f" && echo "  OK $f" >> "$LOG" || echo "  FAIL $f" >> "$LOG"
done

echo >> "$LOG"
echo "=== exclusion markers ===" >> "$LOG"
for a in riscv64 arm32 aarch64; do
  M="build-deliver-$a/Testing/Temporary/excluded-tests.txt"
  if [ -f "$M" ]; then
    echo "  $a: $(sed -n 's/^excluded=//p' "$M")" >> "$LOG"
  else
    echo "  $a: (no marker)" >> "$LOG"
  fi
done

echo >> "$LOG"
echo "=== coverage gate ===" >> "$LOG"
timeout 300 bash scripts/check-tree-coverage.sh > build/sp245-tc3.log 2>&1
echo "  rc=$?" >> "$LOG"
tail -1 build/sp245-tc3.log >> "$LOG"
grep -E 'deliver-(riscv64|arm32|aarch64)' build/tree-coverage.log | sed 's/^/  /' >> "$LOG"

echo >> "$LOG"
echo "=== perf-floor-gate selftest (unchanged) ===" >> "$LOG"
timeout 300 bash scripts/perf-floor-gate.sh --selftest > build/sp245-st.log 2>&1
echo "  rc=$?" >> "$LOG"
tail -1 build/sp245-st.log >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

