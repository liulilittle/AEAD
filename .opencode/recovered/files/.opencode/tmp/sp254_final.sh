#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp254-final.log"
: > "$LOG"

echo "=== C0: rebuild (zero errors, zero warnings) ===" >> "$LOG"
cmake --build build/wsl-release-native --parallel 16 --target bench_cxx_overhead >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== selftest ===" >> "$LOG"
python3 .opencode/tmp/sp254_selftest.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== ctest (cxx) ===" >> "$LOG"
ctest --test-dir build/wsl-release-native -R 'cxx|tls_asio' --output-on-failure >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== doc gates still pass ===" >> "$LOG"
for g in check-doc-args.py check-doc-values.py check-doc-commands.py; do
  python3 "scripts/$g" >> "$LOG" 2>&1
  echo "  $g rc=$?" >> "$LOG"
done

echo >> "$LOG"
echo "=== documented benchmark invocations ===" >> "$LOG"
BENCH="build/wsl-release-native/tests/cxx/bench_cxx_overhead"
for a in '65536 31' '8192 31'; do
  "$BENCH" $a > /dev/null 2>&1
  echo "  bench_cxx_overhead $a rc=$?" >> "$LOG"
done

cat "$LOG"

