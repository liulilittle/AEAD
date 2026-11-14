#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp296-final.log"
: > "$LOG"

echo "=== check-doc-field-comments.py real tree ===" >> "$LOG"
python3 scripts/check-doc-field-comments.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== selftest ===" >> "$LOG"
bash .opencode/tmp/sp296_selftest.sh >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== full aggregate ===" >> "$LOG"
bash scripts/check-doc-gates.sh >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

grep -E "rc=|RESULT|SELFTEST|aead_aead_params" "$LOG" | tail -8

