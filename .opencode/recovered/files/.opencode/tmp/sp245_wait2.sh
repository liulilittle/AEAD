#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
sleep 240
LOG="$ROOT/build/sp245-final2.log"
: > "$LOG"
for a in riscv64 arm32 aarch64; do
  echo "--- $a:" >> "$LOG"
  tail -2 "build/sp245-${a}b.log" 2>/dev/null >> "$LOG"
  LT="build-deliver-$a/Testing/Temporary/LastTest.log"
  echo "  recorded=$(grep -cE '^[0-9]+/[0-9]+ Test: ' "$LT" 2>/dev/null || echo 0)" >> "$LOG"
done
echo "=== coverage gate ===" >> "$LOG"
timeout 300 bash scripts/check-tree-coverage.sh > build/sp245-tc.log 2>&1
echo "  rc=$?" >> "$LOG"
tail -1 build/sp245-tc.log >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

