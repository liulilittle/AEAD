#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
OUT=.opencode/tmp/sp241-fair
LOG=build/sp241-dispatch.log
: > "$LOG"

# Prove the accelerated kernels are the ones running, not the portable fallback.
# AEAD_TEST_VERBOSE makes the dispatcher report its choice.
echo "=== dispatch report for the legacy primitives ===" >> "$LOG"
for prim in camellia aria des; do
  echo "--- $prim ---" >> "$LOG"
  case $prim in
    camellia) BIN=./build/wsl-release-native/tests/smoke/test_smoke ;;
    aria)     BIN=./build/wsl-release-native/tests/smoke/test_smoke ;;
    des)      BIN=./build/wsl-release-native/tests/smoke/test_smoke ;;
  esac
  AEAD_TEST_VERBOSE=1 AEAD_FORCE_BACKEND=auto "$BIN" --filter "*$prim*" 2>&1 \
    | grep -iE 'backend|gfni|bitsliced|soft|kernel' | head -6 >> "$LOG"
done

echo >> "$LOG"
echo "=== which backend does the library pick? ===" >> "$LOG"
AEAD_TEST_VERBOSE=1 ./build/wsl-release-native/tests/smoke/test_smoke 2>&1 \
  | grep -iE 'backend|BEST' | head -8 >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

