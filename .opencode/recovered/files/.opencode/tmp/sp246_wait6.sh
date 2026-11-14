#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
sleep 200
LOG="$ROOT/build/sp246-wait6.log"
: > "$LOG"
echo "--- async gate:" >> "$LOG"
tail -2 build/sp246-async3.log 2>/dev/null >> "$LOG"
echo "  log recorded=$(grep -cE '^[0-9]+/[0-9]+ Test: ' build/async-usability/Testing/Temporary/LastTest.log 2>/dev/null || echo 0)" >> "$LOG"
echo "=== coverage gate ===" >> "$LOG"
timeout 300 bash scripts/check-tree-coverage.sh > build/sp246-tc4.log 2>&1
echo "  rc=$?" >> "$LOG"
tail -1 build/sp246-tc4.log >> "$LOG"
grep -E '^GAP|^PARTIAL' build/tree-coverage.log | sed 's/^/  /' >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

