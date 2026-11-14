#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp240-wiring.log
cp .opencode/tmp/sp240-lasttest.bak build/wsl-release-native/Testing/Temporary/LastTest.log
echo "=== restore the record ===" >> "$LOG"
echo "  recorded=$(grep -cE '^[0-9]+/[0-9]+ Test: ' build/wsl-release-native/Testing/Temporary/LastTest.log)" >> "$LOG"
echo "=== direct gate re-run: must PASS ===" >> "$LOG"
timeout 300 bash scripts/check-tree-coverage.sh > build/sp240-wiring-green.log 2>&1
echo "  rc=$? (expect 0)" >> "$LOG"
tail -2 build/sp240-wiring-green.log >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

