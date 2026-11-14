#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp279-final.log"
: > "$LOG"

echo "=== check-doc-pair-consistency.py (real tree) ===" >> "$LOG"
python3 scripts/check-doc-pair-consistency.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== check-doc-enum-comments.py (real tree) ===" >> "$LOG"
python3 scripts/check-doc-enum-comments.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== selftest ===" >> "$LOG"
bash .opencode/tmp/sp279_selftest.sh >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== full aggregate ===" >> "$LOG"
bash scripts/check-doc-gates.sh >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

grep -E '^(===|  rc|RESULT|SELFTEST)' "$LOG" | tail -12

