#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
echo "recorded=$(grep -cE '^[0-9]+/[0-9]+ Test: ' build/wsl-release-native/Testing/Temporary/LastTest.log)"
timeout 300 bash scripts/check-tree-coverage.sh > build/sp240-direct.log 2>&1
echo "direct gate rc=$?"
tail -2 build/sp240-direct.log

