#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD/build/wsl-release-native || exit 1
BIN=tests/pq/test_pq_simd
ls -la "$BIN" 2>&1 | head -1
echo "--- native run:"
timeout 300 "$BIN" > /mnt/f/AEAD/build/sp236-pqsimd-native.log 2>&1
echo "  native EXIT=$?"
tail -3 /mnt/f/AEAD/build/sp236-pqsimd-native.log
echo "--- qemu64 soft:"
timeout 300 qemu-x86_64 -cpu qemu64 "$BIN" > /mnt/f/AEAD/build/sp236-pqsimd-qemu.log 2>&1
echo "  qemu EXIT=$?"
tail -5 /mnt/f/AEAD/build/sp236-pqsimd-qemu.log

