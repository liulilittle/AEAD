#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp254-verify.log"
: > "$LOG"

BENCH="build/wsl-release-native/tests/cxx/bench_cxx_overhead"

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
echo "=== reps=0 ===" >> "$LOG"
"$BENCH" 65536 0 >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== too many args ===" >> "$LOG"
"$BENCH" 65536 31 extra >> "$LOG" 2>&1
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

echo >> "$LOG"
echo "=== trailing garbage: 65536x ===" >> "$LOG"
"$BENCH" 65536x 3 >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

cat "$LOG"

