#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp253-reps.log"
: > "$LOG"

echo "=== current --reps handling ===" >> "$LOG"
grep -n 'REPS' scripts/check-cxx-overhead.sh >> "$LOG"
echo >> "$LOG"
echo "=== --reps notanumber ===" >> "$LOG"
timeout 120 bash scripts/check-cxx-overhead.sh --reps notanumber >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"
echo >> "$LOG"
echo "=== --reps 0 ===" >> "$LOG"
timeout 120 bash scripts/check-cxx-overhead.sh --reps 0 >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"
echo >> "$LOG"
echo "=== --reps -1 ===" >> "$LOG"
timeout 120 bash scripts/check-cxx-overhead.sh --reps -1 >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

cat "$LOG"

