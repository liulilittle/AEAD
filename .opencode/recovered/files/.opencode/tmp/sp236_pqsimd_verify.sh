#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp236-pqsimd-verify.log
: > "$LOG"
echo "=== rebuild (0 warnings required) ===" >> "$LOG"
cmake --build build/wsl-release-native --target test_pq_simd > build/sp236-pq-build.log 2>&1
echo "  build EXIT=$?" >> "$LOG"
echo "  warn+err: $(grep -icE 'warning|error' build/sp236-pq-build.log)" >> "$LOG"
echo "=== native (must still exercise BOTH kernels: avx512vl=1) ===" >> "$LOG"
timeout 300 ./build/wsl-release-native/tests/pq/test_pq_simd > build/sp236-pq-native.log 2>&1
echo "  native EXIT=$?" >> "$LOG"
grep -c 'OK ]' build/sp236-pq-native.log | sed 's/^/  OK count: /' >> "$LOG"
echo "=== qemu Haswell (must skip VL, not trap) ===" >> "$LOG"
timeout 300 qemu-x86_64 -cpu Haswell ./build/wsl-release-native/tests/pq/test_pq_simd > build/sp236-pq-hw.log 2>&1
echo "  Haswell EXIT=$? (want 0)" >> "$LOG"
tail -2 build/sp236-pq-hw.log >> "$LOG"
echo "=== qemu max (avx512vl=0 per CPUID, so also skipped) ===" >> "$LOG"
timeout 300 qemu-x86_64 -cpu max ./build/wsl-release-native/tests/pq/test_pq_simd > build/sp236-pq-mx.log 2>&1
echo "  max EXIT=$? (want 0)" >> "$LOG"
tail -2 build/sp236-pq-mx.log >> "$LOG"
echo "=== DONE" >> "$LOG"

