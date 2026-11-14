#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
sleep 280
LOG="$ROOT/build/sp246-wait.log"
: > "$LOG"
for f in async sp5tls tlslegacy; do
  echo "--- $f:"
  tail -2 "build/sp246-$f.log" 2>/dev/null
done >> "$LOG"
echo "=== records ===" >> "$LOG"
for d in build/async-usability build/sp5-tls build/tls-legacy-fix; do
  LT="$d/Testing/Temporary/LastTest.log"
  echo "  $d recorded=$(grep -cE '^[0-9]+/[0-9]+ Test: ' "$LT" 2>/dev/null || echo 0)" >> "$LOG"
done
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

