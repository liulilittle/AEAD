#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp236-gcm-verify.log
: > "$LOG"
cmake --build build/wsl-release-native --target test_aead_gcm > build/sp236-gcm-build.log 2>&1
echo "build EXIT=$? warn=$(grep -icE 'warning|error' build/sp236-gcm-build.log)" >> "$LOG"
echo "=== native (accelerated present -> must still run the fused checks) ===" >> "$LOG"
timeout 300 ./build/wsl-release-native/tests/aead/test_aead_gcm > build/sp236-gcm-n.log 2>&1
echo "  native EXIT=$?" >> "$LOG"
grep -c 'OK ]' build/sp236-gcm-n.log | sed 's/^/  OK: /' >> "$LOG"
grep -c 'skip' build/sp236-gcm-n.log | sed 's/^/  skips: /' >> "$LOG"
for cpu in qemu64 Nehalem Haswell max; do
  timeout 300 qemu-x86_64 -cpu "$cpu" ./build/wsl-release-native/tests/aead/test_aead_gcm \
      > "build/sp236-gcm-$cpu.log" 2>&1
  echo "  $cpu EXIT=$?" >> "$LOG"
done
echo "=== constant_time on qemu64 ===" >> "$LOG"
timeout 300 qemu-x86_64 -cpu qemu64 ./build/wsl-release-native/tests/aead/test_constant_time \
    > build/sp236-ct-qemu.log 2>&1
echo "  EXIT=$?" >> "$LOG"
grep -E 'FAILED|FAIL ' build/sp236-ct-qemu.log | head -3 >> "$LOG"
echo "=== DONE" >> "$LOG"

