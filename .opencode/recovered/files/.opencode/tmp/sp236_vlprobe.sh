#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LIB=build/wsl-release-native/libaead.a
gcc -std=gnu99 -O2 -Iinclude -o .opencode/tmp/sp236_vlprobe .opencode/tmp/sp236_vlprobe.c "$LIB" 2>&1 | head -5
echo "=== native:"
timeout 60 .opencode/tmp/sp236_vlprobe 2>&1 | tail -4
echo "=== qemu Haswell:"
timeout 60 qemu-x86_64 -cpu Haswell .opencode/tmp/sp236_vlprobe 2>&1 | grep -v warning | tail -4
echo "=== qemu max:"
timeout 60 qemu-x86_64 -cpu max .opencode/tmp/sp236_vlprobe 2>&1 | grep -v warning | tail -4

