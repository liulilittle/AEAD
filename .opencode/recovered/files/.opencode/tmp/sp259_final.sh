#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp259-final.log"
: > "$LOG"

echo "=== inlined-macro value gate ===" >> "$LOG"
python3 scripts/check-doc-macro-values.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== selftest ===" >> "$LOG"
python3 .opencode/tmp/sp259_selftest.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== unused-macro report ===" >> "$LOG"
python3 scripts/check-doc-macro-usage.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== other doc gates ===" >> "$LOG"
for g in check-doc-pair-consistency.py check-doc-args.py check-doc-values.py check-doc-commands.py; do
  python3 "scripts/$g" >> "$LOG" 2>&1
  echo "  $g rc=$?" >> "$LOG"
done

cat "$LOG"

