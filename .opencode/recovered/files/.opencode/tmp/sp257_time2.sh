#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp257-time2.log"
: > "$LOG"

cmake --build build/wsl-release-native --parallel 16 --target aead_perf_bench >> "$LOG" 2>&1
echo "build rc=$?" >> "$LOG"

EXE="build/wsl-release-native/bench/aead_perf_bench"
for a in "--lengths 16777216 --reps 3" "--lengths 16777217 --reps 3" "--reps 10000 --lengths 64"; do
  t0=$(date +%s)
  timeout 90 "$EXE" modes $a --no-openssl --no-soft >> "$LOG" 2>&1
  rc=$?
  t1=$(date +%s)
  echo "  modes $a rc=$rc ($((t1 - t0))s)" >> "$LOG"
done

cat "$LOG"

