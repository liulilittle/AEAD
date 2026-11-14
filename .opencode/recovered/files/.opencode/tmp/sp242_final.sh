#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp242-final.log
: > "$LOG"

echo "=== §1.9 present ===" >> "$LOG"
grep -n '### 1.9 Name the backend' docs/performance.md >> "$LOG"

echo >> "$LOG"
echo "=== §5 backend list vs measured dispatch ===" >> "$LOG"
grep -oE '(MD5|SHA-1/SHA-224/SHA-256|SHA-384/SHA-512/SHA-512/224/SHA-512/256|SHA3-\*/SHAKE\*|BLAKE2b/BLAKE2s) → `[a-z0-9*-]+`' docs/performance.md >> "$LOG"

echo >> "$LOG"
echo "=== §7.2 switch command ===" >> "$LOG"
grep -n 'AEAD_DIGEST_BACKEND=<tier>' docs/performance.md | head -3 >> "$LOG"

echo >> "$LOG"
echo "=== doc claim check vs live dispatch ===" >> "$LOG"
BIN=./build/wsl-release-native/tests/digest/test_digest_dispatch
AEAD_TEST_VERBOSE=1 timeout 120 "$BIN" 2>&1 | grep -E 'dispatch: (MD5|SHA-1|BLAKE2b) ' | head -3 >> "$LOG"

echo >> "$LOG"
echo "=== falsifiability: SHA-256 auto vs soft ===" >> "$LOG"
a=$(timeout 200 ./build/wsl-release-native/tests/digest/bench_digest 2>/dev/null | awk '/^SHA-256/{print $2}')
b=$(AEAD_DIGEST_BACKEND=soft timeout 200 ./build/wsl-release-native/tests/digest/bench_digest 2>/dev/null | awk '/^SHA-256/{print $2}')
echo "  auto=$a soft=$b" >> "$LOG"
[ "$a" != "$b" ] && echo "  DIFFER (load-bearing)" >> "$LOG" || echo "  IDENTICAL (decorative)" >> "$LOG"

echo >> "$LOG"
echo "=== tree coverage gate ===" >> "$LOG"
timeout 300 bash scripts/check-tree-coverage.sh > build/sp242-gate.log 2>&1
echo "  rc=$?" >> "$LOG"
tail -1 build/sp242-gate.log >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

