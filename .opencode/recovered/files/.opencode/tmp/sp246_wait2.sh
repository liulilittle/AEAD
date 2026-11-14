#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
sleep 200
LOG="$ROOT/build/sp246-wait2.log"
: > "$LOG"
echo "--- async:" >> "$LOG"
tail -3 build/sp246-async.log 2>/dev/null >> "$LOG"
echo "  recorded=$(grep -cE '^[0-9]+/[0-9]+ Test: ' build/async-usability/Testing/Temporary/LastTest.log 2>/dev/null || echo 0)" >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

