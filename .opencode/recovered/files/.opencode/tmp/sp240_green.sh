#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
timeout 300 bash scripts/check-tree-coverage.sh > build/sp240-green.log 2>&1
echo "green rc=$?"
tail -2 build/sp240-green.log

