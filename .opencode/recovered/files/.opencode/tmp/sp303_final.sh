#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp303-final.log"
: > "$LOG"

echo "=== three gates real tree ===" >> "$LOG"
for g in check-doc-args.py check-doc-commands.py check-doc-values.py; do
    python3 "scripts/$g" >> "$LOG" 2>&1
    echo "  $g rc=$?" >> "$LOG"
done

echo >> "$LOG"
echo "=== selftest ===" >> "$LOG"
bash .opencode/tmp/sp303_selftest.sh >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== full aggregate ===" >> "$LOG"
bash scripts/check-doc-gates.sh >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

grep -E "rc=|RESULT|SELFTEST" "$LOG" | tail -8

