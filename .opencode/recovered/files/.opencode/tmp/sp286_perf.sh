#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp286-perf.log"
: > "$LOG"

echo "=== perf-floor-gate.sh ===" >> "$LOG"
bash scripts/perf-floor-gate.sh >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== ctest build-deliver ===" >> "$LOG"
ctest --test-dir build-deliver -j4 >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

grep -E "rc=|tests passed|tests failed" "$LOG" | tail -6

