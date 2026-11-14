#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
BIN=./build/wsl-release-native/tests/aead/test_aead_gcm
echo "=== native:"
timeout 300 "$BIN" > build/sp236-gcm-native.log 2>&1
echo "  native EXIT=$?"
tail -2 build/sp236-gcm-native.log
echo "=== qemu64 soft:"
timeout 300 qemu-x86_64 -cpu qemu64 "$BIN" > build/sp236-gcm-qemu.log 2>&1
echo "  qemu64 EXIT=$?"
tail -6 build/sp236-gcm-qemu.log

