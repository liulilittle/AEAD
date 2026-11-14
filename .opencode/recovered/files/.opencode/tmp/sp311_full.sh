#!/usr/bin/env bash
cd /mnt/f/AEAD || exit 1
ctest --test-dir build/wsl-release-native > /tmp/full.log 2>&1
echo "rc=$?"
grep -E "tests passed|tests failed" /tmp/full.log

