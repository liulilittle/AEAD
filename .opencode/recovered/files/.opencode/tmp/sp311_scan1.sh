#!/usr/bin/env bash
cd /mnt/f/AEAD || exit 1
ctest --test-dir build/wsl-release-native -N 2>&1 | grep -E "core|soft" | head -10

