#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp272-final.log"
: > "$LOG"

echo "=== header self-containment (new gate) ===" >> "$LOG"
bash scripts/check-header-self-containment.sh >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== selftest ===" >> "$LOG"
bash .opencode/tmp/sp272_selftest.sh >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== other gates ===" >> "$LOG"
for g in check-internal-comments.py check-doc-api-comments.py \
         check-doc-enum-comments.py check-doc-field-comments.py \
         check-macro-shifts.py check-doc-orphans.py check-doc-typedefs.py \
         check-doc-enums.py check-doc-structs.py check-doc-signatures.py \
         check-doc-pair-consistency.py check-doc-args.py check-doc-values.py \
         check-doc-commands.py check-doc-macro-values.py check-doc-macro-usage.py; do
  python3 "scripts/$g" >> "$LOG" 2>&1
  echo "  $g rc=$?" >> "$LOG"
done

grep -E '^(===|  rc|  check|RESULT|SELFTEST)' "$LOG"

