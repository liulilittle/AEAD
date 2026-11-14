#!/usr/bin/env bash
# SP236: confirm the timing lock serialises test_constant_time cells in the matrix.
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp236-ctlock.log
: > "$LOG"
echo "=== run only test_constant_time across all x86 CPUs, soft ===" >> "$LOG"
timeout 900 bash scripts/qemu-matrix.sh --only 'test_constant_time' --backends soft \
    > build/sp236-ctlock-run.log 2>&1
echo "  EXIT=$? (want 0)" >> "$LOG"
grep -E 'constant_time|RESULT|failed' build/sp236-ctlock-run.log | tail -10 >> "$LOG"
echo "=== DONE" >> "$LOG"

