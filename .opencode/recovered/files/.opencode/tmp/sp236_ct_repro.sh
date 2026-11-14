#!/usr/bin/env bash
# SP236: reproduce the matrix cell exactly as the matrix runs it, with output kept.
set -u
cd /mnt/f/AEAD || exit 1
BIN=build/wsl-release-native/tests/modes/test_constant_time
LOG=build/sp236-ct-repro.log
: > "$LOG"
for i in $(seq 1 6); do
  AEAD_FORCE_BACKEND=soft timeout 300 qemu-x86_64 -cpu qemu64 "$BIN" \
      > "build/sp236-ct-repro-$i.log" 2>&1
  rc=$?
  echo "run $i EXIT=$rc" >> "$LOG"
  if [ "$rc" -ne 0 ]; then
    grep -E 'FAILED|FAIL |rounds flagged' "build/sp236-ct-repro-$i.log" | tail -6 >> "$LOG"
  fi
done
cat "$LOG"

