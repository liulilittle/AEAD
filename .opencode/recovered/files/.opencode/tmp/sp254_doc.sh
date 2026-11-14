#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp254-doc.log"
: > "$LOG"

BENCH="build/wsl-release-native/tests/cxx/bench_cxx_overhead"

echo "=== docs/performance.md:890 documents: bench_cxx_overhead 65536 31 ===" >> "$LOG"
"$BENCH" 65536 31 > /dev/null 2>&1
echo "  rc=$?" >> "$LOG"

echo "=== docs/performance.md:891 documents: bench_cxx_overhead 8192 31 ===" >> "$LOG"
"$BENCH" 8192 31 > /dev/null 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== the script's own sizes (65536, 8192) ===" >> "$LOG"
for s in 65536 8192; do
  "$BENCH" "$s" 31 > /dev/null 2>&1
  echo "  size=$s rc=$?" >> "$LOG"
done

echo >> "$LOG"
echo "=== how many docs invoke the benchmark directly? ===" >> "$LOG"
grep -rn 'bench_cxx_overhead' docs/*.md README.md 2>/dev/null >> "$LOG"

cat "$LOG"

