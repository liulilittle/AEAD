#!/usr/bin/env bash
cd /mnt/f/AEAD || exit 1
cmake --build build/wsl-release-native > /tmp/b.log 2>&1
echo "rc=$?"
grep -iE "error|warning" /tmp/b.log | head -10

