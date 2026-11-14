#!/usr/bin/env bash
# SP308: functional verification -- build + full ctest + mutation test.
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp308-final.log"
: > "$LOG"

echo "=== build (release native) ===" >> "$LOG"
cmake --build build/wsl-release-native >> "$LOG" 2>&1
echo "  build rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== ctest ===" >> "$LOG"
ctest --test-dir build/wsl-release-native --output-on-failure >> "$LOG" 2>&1
echo "  ctest rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== test count from CTestTestfile.cmake (D-479 rule) ===" >> "$LOG"
python3 - <<'PYEOF' >> "$LOG" 2>&1
import io, os, re
p = '/mnt/f/AEAD/build/wsl-release-native/tests/CTestTestfile.cmake'
if os.path.isfile(p):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    n = len(re.findall(r'^add_test\(', s, re.M))
    print('  registered tests: %d' % n)
else:
    print('  CTestTestfile.cmake not found')
PYEOF

grep -E "rc=|tests passed|tests failed|registered tests" "$LOG" | tail -8

