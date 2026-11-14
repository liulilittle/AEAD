#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
echo "=== build test_pq_simd (warnings must stay 0) ==="
cmake --build build/wsl-release-native --target test_pq_simd > build/sp236-pqsimd-build.log 2>&1
echo "  build EXIT=$?"
grep -icE 'warning|error' build/sp236-pqsimd-build.log | sed 's/^/  warn+err lines: /'
echo "=== native run ==="
timeout 300 ./build/wsl-release-native/tests/pq/test_pq_simd > build/sp236-pqsimd-native2.log 2>&1
echo "  native EXIT=$?"
tail -2 build/sp236-pqsimd-native2.log
echo "=== qemu64 (no AVX) ==="
timeout 300 qemu-x86_64 -cpu qemu64 ./build/wsl-release-native/tests/pq/test_pq_simd > build/sp236-pqsimd-qemu64.log 2>&1
echo "  qemu64 EXIT=$?"
grep -E 'x4_tiers|skip' build/sp236-pqsimd-qemu64.log | tail -3
echo "=== qemu max (AVX-512VL present) ==="
timeout 300 qemu-x86_64 -cpu max ./build/wsl-release-native/tests/pq/test_pq_simd > build/sp236-pqsimd-qemumax.log 2>&1
echo "  qemu max EXIT=$?"
tail -2 build/sp236-pqsimd-qemumax.log

