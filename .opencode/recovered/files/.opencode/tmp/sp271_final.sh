#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp271-final.log"
: > "$LOG"

echo "=== internal comments ===" >> "$LOG"
python3 scripts/check-internal-comments.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== api comments ===" >> "$LOG"
python3 scripts/check-doc-api-comments.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== selftests ===" >> "$LOG"
python3 .opencode/tmp/sp270_selftest.py >> "$LOG" 2>&1
echo "  sp270 rc=$?" >> "$LOG"
python3 .opencode/tmp/sp269_selftest.py >> "$LOG" 2>&1
echo "  sp269 rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== other gates ===" >> "$LOG"
for g in check-doc-enum-comments.py check-doc-field-comments.py \
         check-macro-shifts.py check-doc-orphans.py check-doc-typedefs.py \
         check-doc-enums.py check-doc-structs.py check-doc-signatures.py \
         check-doc-pair-consistency.py check-doc-args.py check-doc-values.py \
         check-doc-commands.py check-doc-macro-values.py check-doc-macro-usage.py; do
  python3 "scripts/$g" >> "$LOG" 2>&1
  echo "  $g rc=$?" >> "$LOG"
done

grep -E '^(===|  rc|  sp|  check|RESULT|SELFTEST)' "$LOG"

