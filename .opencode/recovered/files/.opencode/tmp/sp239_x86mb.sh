#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp239-x86mb.log
: > "$LOG"
echo "=== documented build (-march=native -maes), with the library linked ===" >> "$LOG"
gcc -std=c99 -O2 -march=native -maes -Iinclude -Iscripts/floor-model \
    -o .opencode/tmp/sp239-x86mb scripts/floor-model/x86_microbench.c \
    build/wsl-release-native/libaead.a > build/sp239-x86mb-cc.log 2>&1
echo "  compile EXIT=$?" >> "$LOG"
head -3 build/sp239-x86mb-cc.log >> "$LOG"
if [ -x .opencode/tmp/sp239-x86mb ]; then
  timeout 300 .opencode/tmp/sp239-x86mb > build/sp239-x86mb-run.log 2>&1
  echo "  run EXIT=$?" >> "$LOG"
  tail -4 build/sp239-x86mb-run.log >> "$LOG"
fi
echo "=== DONE" >> "$LOG"

