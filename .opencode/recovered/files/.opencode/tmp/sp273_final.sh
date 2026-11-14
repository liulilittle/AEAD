#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp273-final.log"
: > "$LOG"

echo "=== aggregate gates ===" >> "$LOG"
bash scripts/check-doc-gates.sh >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== selftest ===" >> "$LOG"
bash .opencode/tmp/sp273_selftest.sh >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== build-all.sh syntax ===" >> "$LOG"
bash -n scripts/build-all.sh >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== build-all.sh stage list ===" >> "$LOG"
grep -n 'run_stage\|documentation/code gates' scripts/build-all.sh >> "$LOG" 2>&1

grep -E '^(===|  rc|RESULT|SELFTEST|.*run_stage)' "$LOG"

