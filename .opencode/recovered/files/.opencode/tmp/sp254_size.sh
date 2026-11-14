#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp254-size.log"
: > "$LOG"

BENCH="build/wsl-release-native/tests/cxx/bench_cxx_overhead"
if [ ! -x "$BENCH" ]; then
  echo "benchmark not built at $BENCH" >> "$LOG"
  exit 0
fi

echo "=== size=65536 (default) ===" >> "$LOG"
"$BENCH" 65536 3 >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"
echo >> "$LOG"
echo "=== size=notanumber ===" >> "$LOG"
"$BENCH" notanumber 3 >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"
echo >> "$LOG"
echo "=== size=0 ===" >> "$LOG"
"$BENCH" 0 3 >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"
echo >> "$LOG"
echo "=== size=-1 ===" >> "$LOG"
"$BENCH" -1 3 >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

cat "$LOG"

