#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp287-final.log"
: > "$LOG"

echo "=== check-doc-enum-comments.py real tree ===" >> "$LOG"
python3 scripts/check-doc-enum-comments.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== selftest ===" >> "$LOG"
bash .opencode/tmp/sp287_selftest.sh >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== full aggregate ===" >> "$LOG"
bash scripts/check-doc-gates.sh >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

grep -E "rc=|RESULT|SELFTEST|enums scanned" "$LOG" | tail -8

