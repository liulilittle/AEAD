#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
timeout 300 bash scripts/check-tree-coverage.sh > build/sp240-real-default.log 2>&1
echo "default rc=$?"
tail -4 build/sp240-real-default.log
echo "--- with --warn-partial:"
timeout 300 bash scripts/check-tree-coverage.sh --warn-partial > build/sp240-real-warn.log 2>&1
echo "warn rc=$?"
tail -2 build/sp240-real-warn.log

