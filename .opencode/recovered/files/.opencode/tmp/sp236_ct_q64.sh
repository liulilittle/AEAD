#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
BIN=./build/wsl-release-native/tests/modes/test_constant_time
LOG=build/sp236-ct-q64-soft.log
: > "$LOG"
echo "=== qemu64 soft, 8 repetitions (the failing cell) ===" >> "$LOG"
for i in $(seq 1 8); do
  AEAD_FORCE_BACKEND=soft timeout 300 qemu-x86_64 -cpu qemu64 "$BIN" > "build/sp236-ct-q64-$i.log" 2>&1
  rc=$?
  echo "  run $i EXIT=$rc" >> "$LOG"
  grep -E 'FAILED|FAIL ' "build/sp236-ct-q64-$i.log" | head -2 >> "$LOG"
done
echo "=== DONE" >> "$LOG"

