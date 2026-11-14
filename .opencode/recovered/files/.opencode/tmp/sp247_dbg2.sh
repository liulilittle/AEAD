#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
NFIX="$ROOT/.opencode/tmp/tree-coverage-nested"
rm -rf "$NFIX"
mkdir -p "$NFIX/build-fixture/empty/build/Testing/Temporary"
: > "$NFIX/build-fixture/empty/build/CMakeCache.txt"
printf 'add_test(t1 COMMAND "${CMAKE_COMMAND}" -E echo)\n' > "$NFIX/build-fixture/empty/build/CTestTestfile.cmake"
echo "=== files ==="
find "$NFIX" -type f | sort
echo "=== gate output ==="
bash "$ROOT/scripts/check-tree-coverage.sh" --root "$NFIX" 2>&1
echo "rc=$?"

