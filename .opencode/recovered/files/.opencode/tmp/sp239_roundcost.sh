#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp239-roundcost.log
: > "$LOG"
LIB=build/wsl-release-native/libaead.a
p=scripts/probes/sm4-round-cost-probe.c
out=.opencode/tmp/sp239-sm4-round-cost
echo "=== documented build line (with lib linked) ===" >> "$LOG"
gcc -O2 -mgfni -mavx512f -mavx512vl -Iinclude -o "$out" "$p" "$LIB" \
    > build/sp239-cc3.log 2>&1
echo "  compile EXIT=$?" >> "$LOG"
head -4 build/sp239-cc3.log >> "$LOG"
if [ -x "$out" ]; then
  echo "=== run (taskset -c 2 as documented) ===" >> "$LOG"
  timeout 300 taskset -c 2 "$out" > build/sp239-run3.log 2>&1
  echo "  run EXIT=$?" >> "$LOG"
  tail -8 build/sp239-run3.log >> "$LOG"
fi
echo "=== DONE" >> "$LOG"

