#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp258-verify.log"
: > "$LOG"

EXE="build/wsl-release-native/bench/aead_perf_bench"

echo "=== over-limit combinations (must be rc=2) ===" >> "$LOG"
for a in "--reps 10000 --lengths 4194304" "--reps 10000 --lengths 1048576" "--reps 1000 --lengths 4194304" "--reps 100000 --lengths 64"; do
  timeout 20 "$EXE" modes $a --no-openssl --no-soft >> "$LOG" 2>&1
  echo "  modes $a rc=$?" >> "$LOG"
done

echo >> "$LOG"
echo "=== legal combinations (must be rc=0) ===" >> "$LOG"
for a in "--reps 9 --lengths 0,1,15,16,17,63,64,65,127,128,129,1000,4096,8192,65536,1048576" "--reps 10000 --lengths 64" "--reps 3 --lengths 4194304"; do
  timeout 120 "$EXE" modes $a --no-openssl --no-soft >> "$LOG" 2>&1
  echo "  modes $a rc=$?" >> "$LOG"
done

echo >> "$LOG"
echo "=== ctest (bench) ===" >> "$LOG"
ctest --test-dir build/wsl-release-native -R 'bench' --output-on-failure >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

cat "$LOG"

