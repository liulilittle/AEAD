#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp307-final.log"
: > "$LOG"

echo "=== snippet reference check ===" >> "$LOG"
python3 .opencode/tmp/sp307_scan3.py >> "$LOG" 2>&1

echo >> "$LOG"
echo "=== doc_snippets CTest registration ===" >> "$LOG"
python3 .opencode/tmp/sp307_scan4.py >> "$LOG" 2>&1

echo >> "$LOG"
echo "=== full aggregate ===" >> "$LOG"
bash scripts/check-doc-gates.sh >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

grep -E "rc=|RESULT|referenced|doc_snippets" "$LOG" | tail -6

