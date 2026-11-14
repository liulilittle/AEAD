#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp244-lasttest.log
: > "$LOG"
T=build/wsl-release-native
LT="$T/Testing/Temporary/LastTest.log"

echo "=== BEFORE ===" >> "$LOG"
echo "  recorded=$(grep -cE '^[0-9]+/[0-9]+ Test: ' "$LT")" >> "$LOG"
sha256sum "$LT" >> "$LOG"

echo "=== run the gate (which does ctest -N and several ctest -R) ===" >> "$LOG"
setsid nohup bash -c 'cd /mnt/f/AEAD && timeout 580 bash scripts/perf-floor-gate.sh --build-dir build/wsl-release-native --allow-known-gap > /mnt/f/AEAD/build/sp244-gate.log 2>&1; echo EXIT=$? >> /mnt/f/AEAD/build/sp244-gate.log' > /dev/null 2>&1 < /dev/null &
sleep 3
echo "  launched" >> "$LOG"
echo "=== DONE (async) ===" >> "$LOG"
cat "$LOG"

