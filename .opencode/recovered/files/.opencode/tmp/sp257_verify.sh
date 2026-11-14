#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp257-verify.log"
: > "$LOG"

EXE="build/wsl-release-native/bench/aead_perf_bench"

echo "=== over-limit values (must be rc=2, named) ===" >> "$LOG"
for a in "--reps 100001" "--reps 100000000" "--reps 100000" "--warmup 60001" "--lengths 67108865" "--lengths 1073741824"; do
  timeout 30 "$EXE" modes $a --no-openssl --no-soft >> "$LOG" 2>&1
  echo "  modes $a rc=$?" >> "$LOG"
done

echo >> "$LOG"
echo "=== at-limit and legal values (must be rc=0) ===" >> "$LOG"
for a in "--reps 3" "--reps 100000" "--warmup 0" "--warmup 60000" "--lengths 0" "--lengths 1048576" "--lengths 67108864"; do
  timeout 90 "$EXE" modes $a --no-openssl --no-soft >> "$LOG" 2>&1
  echo "  modes $a rc=$?" >> "$LOG"
done

echo >> "$LOG"
echo "=== ctest (bench) ===" >> "$LOG"
ctest --test-dir build/wsl-release-native -R 'bench' --output-on-failure >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

cat "$LOG"

