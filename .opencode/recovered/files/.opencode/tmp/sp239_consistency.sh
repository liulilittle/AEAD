#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp239-consistency.log
: > "$LOG"
echo "=== floor-model documents ===" >> "$LOG"
grep -oE 'PERF_FLOOR_[A-Z0-9_]+' scripts/perf-floor-gate.sh | sort -u >> "$LOG"
echo "--- declared floors:" >> "$LOG"
grep -nE 'PERF_FLOOR_|0\.17505|4\.3800|8\.2800|0\.6644|1\.8500' scripts/perf-floor-gate.sh \
  | grep -E '^\s*[0-9]+:\s*(PERF_FLOOR|[0-9])' | head -12 >> "$LOG"
echo "=== probe readings (this run) ===" >> "$LOG"
grep -E 'cyc/block|ticks/perm|cpb' build/sp239-run2-sm4-ctr-floor-probe.log | tail -3 >> "$LOG"
grep -E 'median|perm' build/sp239-run2-sha3-permutation-probe.log | tail -3 >> "$LOG"
echo "=== gate's own floor model test ===" >> "$LOG"
( cd build/wsl-release-native && timeout 300 ctest -R 'floor_model' --output-on-failure \
    > /mnt/f/AEAD/build/sp239-floormodel.log 2>&1 )
echo "  EXIT=$?" >> "$LOG"
grep -E 'tests passed|tests failed|Passed|Failed' build/sp239-floormodel.log | tail -3 >> "$LOG"
echo "=== DONE" >> "$LOG"

