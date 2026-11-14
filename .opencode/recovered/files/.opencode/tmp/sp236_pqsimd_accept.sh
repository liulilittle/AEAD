#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp236-pqsimd-accept.log
: > "$LOG"
echo "=== test_pq_simd alone, every x86 CPU, soft ===" >> "$LOG"
timeout 900 bash scripts/qemu-matrix.sh --only 'test_pq_simd' --backends soft \
    > build/sp236-pqsimd-matrix.log 2>&1
echo "  EXIT=$? (want 0)" >> "$LOG"
grep -E 'pq_simd|RESULT|failed' build/sp236-pqsimd-matrix.log | tail -10 >> "$LOG"
echo "=== DONE" >> "$LOG"

