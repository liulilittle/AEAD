#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp253-final.log"
: > "$LOG"

echo "=== --reps guard on the real script ===" >> "$LOG"
for v in notanumber 0 -1 3.5; do
  bash scripts/check-cxx-overhead.sh --reps "$v" >> "$LOG" 2>&1
  echo "  --reps $v rc=$?" >> "$LOG"
done

echo >> "$LOG"
echo "=== selftest ===" >> "$LOG"
python3 .opencode/tmp/sp253_selftest.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== other gates still pass ===" >> "$LOG"
python3 scripts/check-doc-args.py >> "$LOG" 2>&1
echo "  args rc=$?" >> "$LOG"
python3 scripts/check-doc-values.py >> "$LOG" 2>&1
echo "  values rc=$?" >> "$LOG"
python3 scripts/check-doc-commands.py >> "$LOG" 2>&1
echo "  commands rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== syntax ===" >> "$LOG"
bash -n scripts/check-cxx-overhead.sh && echo "  OK" >> "$LOG" || echo "  FAIL" >> "$LOG"

cat "$LOG"

