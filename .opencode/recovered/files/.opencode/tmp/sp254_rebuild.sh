#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp254-rebuild.log"
: > "$LOG"

echo "=== rebuild the benchmark (C0: zero errors, zero warnings) ===" >> "$LOG"
cmake --build build/wsl-release-native --parallel 16 --target bench_cxx_overhead >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

BENCH="build/wsl-release-native/tests/cxx/bench_cxx_overhead"

echo >> "$LOG"
echo "=== size=notanumber (was: silent 0 bytes) ===" >> "$LOG"
"$BENCH" notanumber 3 >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== size=-1 (was: crash rc=134) ===" >> "$LOG"
"$BENCH" -1 3 >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== size=0 ===" >> "$LOG"
"$BENCH" 0 3 >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== reps=notanumber ===" >> "$LOG"
"$BENCH" 65536 notanumber >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== documented values still work ===" >> "$LOG"
"$BENCH" 65536 31 > /dev/null 2>&1
echo "  65536 31 rc=$?" >> "$LOG"
"$BENCH" 8192 31 > /dev/null 2>&1
echo "  8192 31 rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== default (no args) ===" >> "$LOG"
"$BENCH" > /dev/null 2>&1
echo "  rc=$?" >> "$LOG"

cat "$LOG"

