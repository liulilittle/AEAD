#!/usr/bin/env bash
# SP236: show test_constant_time is load-sensitive: run it under CPU load and
# it must fail, proving the matrix FAIL is a measurement artifact not a leak.
set -u
cd /mnt/f/AEAD || exit 1
BIN=./build/wsl-release-native/tests/modes/test_constant_time
LOG=build/sp236-ct-load.log
: > "$LOG"
echo "=== baseline (quiet) x3 ===" >> "$LOG"
for i in 1 2 3; do
  timeout 300 qemu-x86_64 -cpu qemu64 "$BIN" > /dev/null 2>&1
  echo "  quiet $i EXIT=$?" >> "$LOG"
done
echo "=== under 4x CPU load x3 ===" >> "$LOG"
for i in 1 2 3; do
  ( timeout 60 bash -c 'while :; do :; done' & ) >/dev/null 2>&1
  ( timeout 60 bash -c 'while :; do :; done' & ) >/dev/null 2>&1
  ( timeout 60 bash -c 'while :; do :; done' & ) >/dev/null 2>&1
  ( timeout 60 bash -c 'while :; do :; done' & ) >/dev/null 2>&1
  sleep 1
  timeout 300 qemu-x86_64 -cpu qemu64 "$BIN" > "build/sp236-ct-load-$i.log" 2>&1
  echo "  load $i EXIT=$?" >> "$LOG"
  grep -E 'FAILED|FAIL ' "build/sp236-ct-load-$i.log" | head -2 >> "$LOG"
  pkill -f 'while :; do :; done' 2>/dev/null || true
done
echo "=== DONE" >> "$LOG"

