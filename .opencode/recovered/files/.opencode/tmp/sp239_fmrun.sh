#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp239-fmrun.log
: > "$LOG"
echo "=== scripts/check-floor-model.py ===" >> "$LOG"
[ -f scripts/check-floor-model.py ] && echo "  exists" >> "$LOG" || echo "  MISSING" >> "$LOG"
echo "=== run each floor-model python ===" >> "$LOG"
for f in scripts/floor-model/*.py; do
  b=$(basename "$f")
  timeout 120 python3 "$f" > "build/sp239-fm-$b.log" 2>&1
  rc=$?
  echo "  $b EXIT=$rc" >> "$LOG"
  if [ "$rc" -ne 0 ]; then head -3 "build/sp239-fm-$b.log" >> "$LOG"; fi
done
echo "=== run x86_microbench ===" >> "$LOG"
gcc -O2 -mavx512f -mbmi -Iinclude -Iscripts/floor-model -o .opencode/tmp/sp239-x86mb \
    scripts/floor-model/x86_microbench.c build/wsl-release-native/libaead.a \
    > build/sp239-fm-cc.log 2>&1
echo "  compile EXIT=$?" >> "$LOG"
if [ -x .opencode/tmp/sp239-x86mb ]; then
  timeout 300 .opencode/tmp/sp239-x86mb > build/sp239-fm-x86mb.log 2>&1
  echo "  run EXIT=$?" >> "$LOG"
  tail -3 build/sp239-fm-x86mb.log >> "$LOG"
fi
echo "=== DONE" >> "$LOG"

