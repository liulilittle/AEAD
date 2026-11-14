#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp256-final.log"
: > "$LOG"

EXE="build/wsl-release-native/bench/aead_perf_bench"

echo "=== illegal values (must be rc=2, named) ===" >> "$LOG"
for a in "--reps notanumber" "--reps 0" "--reps -1" "--reps 65536x" "--warmup notanumber" "--warmup -1" "--lengths 64x,128" "--lengths -1" "--lengths 64,,128"; do
  timeout 30 "$EXE" modes $a --no-openssl >> "$LOG" 2>&1
  echo "  modes $a rc=$?" >> "$LOG"
done

echo >> "$LOG"
echo "=== legal values (must be rc=0) ===" >> "$LOG"
for a in "--reps 3" "--reps 9" "--reps 50" "--warmup 0" "--warmup 1000" "--lengths 0" "--lengths 64" "--lengths 64,128,256"; do
  timeout 60 "$EXE" modes $a --no-openssl --no-soft >> "$LOG" 2>&1
  echo "  modes $a rc=$?" >> "$LOG"
done

echo >> "$LOG"
echo "=== ctest (bench) ===" >> "$LOG"
ctest --test-dir build/wsl-release-native -R 'bench' --output-on-failure >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== doc gates ===" >> "$LOG"
for g in check-doc-args.py check-doc-values.py check-doc-commands.py; do
  python3 "scripts/$g" >> "$LOG" 2>&1
  echo "  $g rc=$?" >> "$LOG"
done

cat "$LOG"

