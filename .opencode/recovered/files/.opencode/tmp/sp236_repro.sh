#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
BIN=./build/wsl-release-native/tests/pq/test_pq_simd
for i in 1 2 3; do
  timeout 300 qemu-x86_64 -cpu Haswell "$BIN" > build/sp236-hw-$i.log 2>&1
  echo "run $i EXIT=$? $(grep -c 'OK ]' build/sp236-hw-$i.log) OK"
  tail -2 build/sp236-hw-$i.log | head -1
done
echo "--- max:"
timeout 300 qemu-x86_64 -cpu max "$BIN" > build/sp236-mx.log 2>&1
echo "  EXIT=$?"
tail -2 build/sp236-mx.log

