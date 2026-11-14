#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp286-build.log"
: > "$LOG"

echo "=== rebuild build-deliver ===" >> "$LOG"
cmake --build build-deliver -j4 >> "$LOG" 2>&1
echo "  build rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== ctest build-deliver ===" >> "$LOG"
ctest --test-dir build-deliver -j4 >> "$LOG" 2>&1
echo "  ctest rc=$?" >> "$LOG"

grep -E "rc=|tests passed|tests failed|warning:|error:" "$LOG" | tail -8

