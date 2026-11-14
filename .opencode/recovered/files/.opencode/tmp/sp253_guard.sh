#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp253-guard.log"
: > "$LOG"

echo "=== syntax ===" >> "$LOG"
bash -n scripts/check-cxx-overhead.sh && echo "  OK" >> "$LOG" || echo "  FAIL" >> "$LOG"

echo >> "$LOG"
echo "=== --reps notanumber ===" >> "$LOG"
bash scripts/check-cxx-overhead.sh --reps notanumber >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== --reps 0 ===" >> "$LOG"
bash scripts/check-cxx-overhead.sh --reps 0 >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== --reps -1 ===" >> "$LOG"
bash scripts/check-cxx-overhead.sh --reps -1 >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== --reps=3 (inline, legal) -- does it get past the guard? ===" >> "$LOG"
timeout 200 bash scripts/check-cxx-overhead.sh --reps=3 --build-dir build/wsl-release-native >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

cat "$LOG"

