#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp305-final.log"
: > "$LOG"

echo "=== four gates real tree ===" >> "$LOG"
for g in check-doc-enums.py check-doc-structs.py check-doc-typedefs.py check-doc-signatures.py; do
    python3 "scripts/$g" >> "$LOG" 2>&1
    echo "  $g rc=$?" >> "$LOG"
done

echo >> "$LOG"
echo "=== selftest ===" >> "$LOG"
bash .opencode/tmp/sp305_selftest.sh >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== full aggregate ===" >> "$LOG"
bash scripts/check-doc-gates.sh >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

grep -E "rc=|RESULT|SELFTEST" "$LOG" | tail -8

