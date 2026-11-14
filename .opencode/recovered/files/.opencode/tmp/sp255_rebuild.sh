#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp255-rebuild.log"
: > "$LOG"

echo "=== C0: rebuild both benchmarks (zero errors, zero warnings) ===" >> "$LOG"
cmake --build build/wsl-release-native --parallel 16 --target bench_digest bench_ed25519 >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== bench_digest ===" >> "$LOG"
BD="build/wsl-release-native/tests/digest/bench_digest"
for a in 'notanumber' '-1' '0' '65536x' '1024' '1048576'; do
  timeout 30 "$BD" "$a" >> "$LOG" 2>&1
  echo "  len=$a rc=$?" >> "$LOG"
done
timeout 30 "$BD" 1024 notanumber >> "$LOG" 2>&1
echo "  reps=notanumber rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== bench_ed25519 ===" >> "$LOG"
BE="build/wsl-release-native/tests/pubkey/bench_ed25519"
for a in 'notanumber' '-1' '0' '65536x' '10'; do
  timeout 30 "$BE" "$a" >> "$LOG" 2>&1
  echo "  iters=$a rc=$?" >> "$LOG"
done
timeout 30 "$BE" 10 notanumber >> "$LOG" 2>&1
echo "  msg_len=notanumber rc=$?" >> "$LOG"

cat "$LOG"

