#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
FIX="$ROOT/.opencode/tmp/tree-coverage-fixture"
echo "=== fixture tree ==="
find "$FIX" -maxdepth 4 -name 'CMakeCache.txt' -o -maxdepth 4 -name 'CTestTestfile.cmake' | sort
echo
echo "=== what does the gate report for it? ==="
bash "$ROOT/scripts/check-tree-coverage.sh" --root "$FIX" 2>&1 | grep -E 'fixture|empty|GAP|PARTIAL' | head -20

