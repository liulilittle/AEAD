#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp306-final.log"
: > "$LOG"

echo "=== ROOT constant consistency ===" >> "$LOG"
python3 .opencode/tmp/sp306_scan1.py >> "$LOG" 2>&1

echo >> "$LOG"
echo "=== full aggregate ===" >> "$LOG"
bash scripts/check-doc-gates.sh >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

grep -E "rc=|RESULT|ROOT values" "$LOG" | tail -6

