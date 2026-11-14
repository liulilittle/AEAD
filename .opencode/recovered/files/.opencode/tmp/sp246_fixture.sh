#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
FIX="$ROOT/.opencode/tmp/tree-coverage-fixture"
rm -rf "$FIX"; mkdir -p "$FIX"
d="$FIX/build-excluded"
mkdir -p "$d/Testing/Temporary"
: > "$d/CMakeCache.txt"
printf 'add_test(NAME t1 COMMAND "${CMAKE_COMMAND}" -E echo)\nadd_test(NAME t2 COMMAND "${CMAKE_COMMAND}" -E echo)\nadd_test(NAME t3 COMMAND "${CMAKE_COMMAND}" -E echo)\n' > "$d/CTestTestfile.cmake"
printf '1/3 Test: t1 ... Passed\n3/3 Test: t3 ... Passed\n' > "$d/Testing/Temporary/LastTest.log"
printf 'excluded=t2\n' > "$d/Testing/Temporary/excluded-tests.txt"

echo "=== what does ctest -N report in the fixture? ==="
( cd "$d" && ctest -N 2>&1 | head -8 )
echo "=== rc=$? ==="
echo "=== the gate's verdict on it ==="
bash "$ROOT/scripts/check-tree-coverage.sh" --root "$FIX" 2>&1 | grep -E 'excluded|PARTIAL|OK'

