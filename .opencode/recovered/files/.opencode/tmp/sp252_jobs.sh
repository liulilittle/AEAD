#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp252-jobs.log"
: > "$LOG"

echo "=== syntax ===" >> "$LOG"
bash -n scripts/build-wsl.sh && echo "  OK" >> "$LOG" || echo "  FAIL" >> "$LOG"

echo >> "$LOG"
echo "=== --jobs notanumber now fails fast? ===" >> "$LOG"
bash scripts/build-wsl.sh release native --jobs notanumber >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== --jobs 0 rejected? ===" >> "$LOG"
bash scripts/build-wsl.sh release native --jobs 0 >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== --jobs 16 accepted (configure starts)? ===" >> "$LOG"
timeout 25 bash scripts/build-wsl.sh release native --jobs 16 >> "$LOG" 2>&1
echo "  rc=$? (124=timeout means it got past argument parsing)" >> "$LOG"

echo >> "$LOG"
echo "=== --jobs=16 inline form ===" >> "$LOG"
timeout 25 bash scripts/build-wsl.sh release native --jobs=16 >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

cat "$LOG"

