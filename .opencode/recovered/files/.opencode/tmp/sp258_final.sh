#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp258-final.log"
: > "$LOG"

EXE="build/wsl-release-native/bench/aead_perf_bench"

echo "=== over-work (rc=2) ===" >> "$LOG"
for a in "--reps 10000 --lengths 4194304" "--reps 10000 --lengths 1048576" "--reps 1000 --lengths 4194304"; do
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

