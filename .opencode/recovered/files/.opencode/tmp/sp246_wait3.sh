#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
bash .opencode/tmp/sp246_restore3.sh > /dev/null 2>&1
sleep 240
LOG="$ROOT/build/sp246-wait3.log"
: > "$LOG"
for f in sp5basio tsan; do
  echo "--- $f:"
  tail -2 "build/sp246-$f.log" 2>/dev/null
done >> "$LOG"
echo "=== records ===" >> "$LOG"
for d in build/sp5b-asio build/tsan; do
  echo "  $d recorded=$(grep -cE '^[0-9]+/[0-9]+ Test: ' "$d/Testing/Temporary/LastTest.log" 2>/dev/null || echo 0)" >> "$LOG"
done
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

