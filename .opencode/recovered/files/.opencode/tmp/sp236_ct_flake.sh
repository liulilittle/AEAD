#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
BIN=./build/wsl-release-native/tests/modes/test_constant_time
LOG=build/sp236-ct-flake.log
: > "$LOG"
echo "=== qemu Nehalem auto, 5 repetitions ===" >> "$LOG"
for i in 1 2 3 4 5; do
  timeout 300 qemu-x86_64 -cpu Nehalem -e 2>/dev/null || true
  timeout 300 qemu-x86_64 -cpu Nehalem "$BIN" > "build/sp236-ct-flake-$i.log" 2>&1
  echo "  run $i EXIT=$?" >> "$LOG"
  grep -E 'FAILED|FAIL ' "build/sp236-ct-flake-$i.log" | head -2 >> "$LOG"
done
echo "=== DONE" >> "$LOG"

