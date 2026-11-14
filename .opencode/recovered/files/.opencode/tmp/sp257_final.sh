#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp257-final.log"
: > "$LOG"

EXE="build/wsl-release-native/bench/aead_perf_bench"

echo "=== over-limit (rc=2) ===" >> "$LOG"
for a in "--reps 10001" "--reps 100000000" "--warmup 5001" "--lengths 4194305" "--lengths 1073741824"; do
  timeout 20 "$EXE" modes $a --no-openssl --no-soft > /dev/null 2>&1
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

