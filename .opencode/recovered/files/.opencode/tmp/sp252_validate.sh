#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp252-values.log"
: > "$LOG"

echo "=== build-wsl.sh: JOBS never validated? ===" >> "$LOG"
grep -n 'JOBS' scripts/build-wsl.sh >> "$LOG"
echo >> "$LOG"
echo "=== check-cxx-overhead.sh: REPS never validated? ===" >> "$LOG"
grep -n 'REPS' scripts/check-cxx-overhead.sh >> "$LOG"
echo >> "$LOG"
echo "=== does an invalid compiler fail fast? ===" >> "$LOG"
bash scripts/build-wsl.sh release native --compiler bogus >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"
echo >> "$LOG"
echo "=== does an invalid mode fail fast? ===" >> "$LOG"
bash scripts/build-wsl.sh bogus native >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"
echo >> "$LOG"
echo "=== does an invalid jobs value fail? ===" >> "$LOG"
bash scripts/build-wsl.sh release native --jobs notanumber >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

cat "$LOG"

