#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp238-bins.log
: > "$LOG"
echo "=== test_pq_slhdsa_be (native x86-64 build) ===" >> "$LOG"
BIN=build/wsl-release-native/tests/pq/test_pq_slhdsa_be
ls -la "$BIN" 2>&1 | head -1 >> "$LOG"
start=$(date +%s)
timeout 900 "$BIN" > build/sp238-slhdsa-be.log 2>&1
rc=$?
end=$(date +%s)
echo "  EXIT=$rc elapsed=$((end-start))s" >> "$LOG"
tail -3 build/sp238-slhdsa-be.log >> "$LOG"
echo "=== test_aead_net via its ctest name net_echo (native) ===" >> "$LOG"
( cd build/wsl-release-native && timeout 300 ctest -R net_echo --output-on-failure > /mnt/f/AEAD/build/sp238-net.log 2>&1 )
echo "  EXIT=$?" >> "$LOG"
grep -E 'tests passed|tests failed|Passed|Failed' build/sp238-net.log | tail -2 >> "$LOG"
echo "=== test_easy (bench artifact, native) ===" >> "$LOG"
BIN2=build/wsl-release-native/bench/test_easy
if [ -x "$BIN2" ]; then
  timeout 300 "$BIN2" > build/sp238-easy.log 2>&1
  echo "  EXIT=$?" >> "$LOG"
  tail -2 build/sp238-easy.log >> "$LOG"
else
  echo "  NOT BUILT in this tree" >> "$LOG"
fi
echo "=== DONE" >> "$LOG"

