#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp286-fail.log"
: > "$LOG"

ctest --test-dir build-deliver -j4 >> "$LOG" 2>&1
echo "ctest rc=$?" >> "$LOG"
grep -E "Failed|\*\*\*" "$LOG" | head -10

