#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp243-tierobs.log
: > "$LOG"

# Is the digest tier observable from bench_digest itself?  If it prints the
# selection, the gate can label its rows with it.
BIN=./build/wsl-release-native/tests/digest/bench_digest
echo "=== bench_digest output header ===" >> "$LOG"
timeout 200 "$BIN" 2>&1 | head -8 >> "$LOG"

echo >> "$LOG"
echo "=== does it mention a tier/backend at all? ===" >> "$LOG"
timeout 200 "$BIN" 2>&1 | grep -iE 'backend|tier|shani|avx2|bmi|soft' | head -6 >> "$LOG"
echo "  (empty = not observable from this binary)" >> "$LOG"

echo >> "$LOG"
echo "=== the dispatch test is the observable source ===" >> "$LOG"
AEAD_TEST_VERBOSE=1 timeout 200 ./build/wsl-release-native/tests/digest/test_digest_dispatch 2>&1 \
  | grep -E 'dispatch: (SHA-512|SHA3-256|SHA3-512|BLAKE2b) ' >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

