#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp256-rebuild.log"
: > "$LOG"

echo "=== C0: rebuild aead_perf_bench (zero errors, zero warnings) ===" >> "$LOG"
cmake --build build/wsl-release-native --parallel 16 --target aead_perf_bench >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

EXE="build/wsl-release-native/bench/aead_perf_bench"
echo >> "$LOG"
echo "=== illegal values ===" >> "$LOG"
for a in "--reps notanumber" "--reps 0" "--reps -1" "--reps 65536x" "--warmup notanumber" "--warmup 0" "--lengths 64x,128" "--lengths -1" "--lengths 0" "--lengths 64,,128"; do
  timeout 30 "$EXE" modes $a --no-openssl >> "$LOG" 2>&1
  echo "  modes $a rc=$?" >> "$LOG"
done

echo >> "$LOG"
echo "=== legal values ===" >> "$LOG"
for a in "--reps 3" "--reps 9" "--reps 50" "--warmup 0" "--lengths 64" "--lengths 64,128,256"; do
  timeout 60 "$EXE" modes $a --no-openssl --no-soft >> "$LOG" 2>&1
  echo "  modes $a rc=$?" >> "$LOG"
done

cat "$LOG"

