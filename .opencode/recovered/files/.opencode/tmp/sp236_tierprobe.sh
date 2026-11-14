#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
gcc -std=gnu99 -O2 -Iinclude -o .opencode/tmp/sp236_tierprobe .opencode/tmp/sp236_tierprobe.c \
    build/wsl-release-native/libaead.a || exit 1
echo "=== native (want avx512vl=1 tier=2 -> VL kernel really runs):"
.opencode/tmp/sp236_tierprobe
echo "=== qemu Haswell (want avx512vl=0 tier=1 -> VL correctly skipped):"
timeout 60 qemu-x86_64 -cpu Haswell .opencode/tmp/sp236_tierprobe 2>/dev/null
echo "=== qemu max:"
timeout 60 qemu-x86_64 -cpu max .opencode/tmp/sp236_tierprobe 2>/dev/null

