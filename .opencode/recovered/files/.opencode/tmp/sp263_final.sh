#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp263-final.log"
: > "$LOG"

echo "=== doc enums (new gate) ===" >> "$LOG"
python3 scripts/check-doc-enums.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== selftest ===" >> "$LOG"
python3 .opencode/tmp/sp263_selftest.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== other doc gates ===" >> "$LOG"
for g in check-doc-structs.py check-doc-signatures.py check-doc-pair-consistency.py \
         check-doc-args.py check-doc-values.py check-doc-commands.py \
         check-doc-macro-values.py check-doc-macro-usage.py; do
  python3 "scripts/$g" >> "$LOG" 2>&1
  echo "  $g rc=$?" >> "$LOG"
done

grep -E '^(===|  rc|  check|RESULT|SELFTEST)' "$LOG"

