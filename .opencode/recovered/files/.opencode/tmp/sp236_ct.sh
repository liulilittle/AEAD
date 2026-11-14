#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
BIN=./build/wsl-release-native/tests/aead/test_constant_time
ls -la "$BIN" 2>&1 | head -1
echo "=== native:"
timeout 300 "$BIN" > build/sp236-ct-native.log 2>&1
echo "  EXIT=$?"
tail -2 build/sp236-ct-native.log
echo "=== qemu64:"
timeout 300 qemu-x86_64 -cpu qemu64 "$BIN" > build/sp236-ct-q64.log 2>&1
echo "  EXIT=$?"
tail -8 build/sp236-ct-q64.log

