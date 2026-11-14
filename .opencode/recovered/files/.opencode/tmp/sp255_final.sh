#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp255-final.log"
: > "$LOG"

echo "=== C0: rebuild both benchmarks ===" >> "$LOG"
cmake --build build/wsl-release-native --parallel 16 --target bench_digest bench_ed25519 >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== selftest ===" >> "$LOG"
python3 .opencode/tmp/sp255_selftest.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== ctest (digest + pubkey) ===" >> "$LOG"
ctest --test-dir build/wsl-release-native -R 'digest|pubkey|ed25519' --output-on-failure >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== documented invocations still work ===" >> "$LOG"
BD="build/wsl-release-native/tests/digest/bench_digest"
BE="build/wsl-release-native/tests/pubkey/bench_ed25519"
"$BD" > /dev/null 2>&1
echo "  bench_digest (no args) rc=$?" >> "$LOG"
"$BE" > /dev/null 2>&1
echo "  bench_ed25519 (no args) rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== doc gates ===" >> "$LOG"
for g in check-doc-args.py check-doc-values.py check-doc-commands.py; do
  python3 "scripts/$g" >> "$LOG" 2>&1
  echo "  $g rc=$?" >> "$LOG"
done

cat "$LOG"

