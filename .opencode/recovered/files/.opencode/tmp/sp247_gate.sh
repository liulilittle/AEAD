#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp247-gate.log"
: > "$LOG"

timeout 300 bash scripts/check-tree-coverage.sh > build/sp247-gate.out 2>&1
echo "rc=$?" >> "$LOG"
echo "=== GAP/PARTIAL count ===" >> "$LOG"
grep -cE '^GAP|^PARTIAL' build/tree-coverage.log >> "$LOG" 2>&1 || echo 0 >> "$LOG"
echo "=== any nested empty/build in the log? ===" >> "$LOG"
grep -E 'empty' build/tree-coverage.log >> "$LOG" 2>&1 || echo "(none)" >> "$LOG"
echo "=== summary ===" >> "$LOG"
tail -1 build/tree-coverage.log >> "$LOG"
echo "=== tree count ===" >> "$LOG"
grep -oE '[0-9]+ test-bearing' build/tree-coverage.log >> "$LOG" 2>&1 || true
echo "=== NOTESTS lines ===" >> "$LOG"
grep -E '^NOTESTS' build/tree-coverage.log >> "$LOG" 2>&1 || true
cat "$LOG"

