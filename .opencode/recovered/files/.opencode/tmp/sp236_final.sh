#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp236-final.log
: > "$LOG"
echo "=== build/wsl-release-native full ctest" >> "$LOG"
( cd build/wsl-release-native && timeout 600 ctest -j16 > /mnt/f/AEAD/build/sp236-native-final.log 2>&1 )
echo "  EXIT=$?" >> "$LOG"
grep -E 'tests passed|tests failed' build/sp236-native-final.log >> "$LOG"
echo "=== build-deliver full ctest" >> "$LOG"
( cd build-deliver && timeout 600 ctest -j16 > /mnt/f/AEAD/build/sp236-deliver-final.log 2>&1 )
echo "  EXIT=$?" >> "$LOG"
grep -E 'tests passed|tests failed' build/sp236-deliver-final.log >> "$LOG"
echo "=== tree coverage gate" >> "$LOG"
timeout 300 bash scripts/check-tree-coverage.sh 2>&1 | tail -2 >> "$LOG"
echo "=== matrix --list sanity (no source files)" >> "$LOG"
timeout 120 bash scripts/qemu-matrix.sh --list 2>&1 | grep -c '\.c ' >> "$LOG"
echo "=== DONE" >> "$LOG"

