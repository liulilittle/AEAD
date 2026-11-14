#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
bash .opencode/tmp/sp245_marker2.sh
sleep 240
for a in arm32 aarch64; do
  echo "--- $a:"
  tail -2 "build/sp245-marker-$a.log" 2>/dev/null
done
echo "=== coverage gate ==="
timeout 300 bash scripts/check-tree-coverage.sh > build/sp245-tc2.log 2>&1
echo "  rc=$?"
tail -1 build/sp245-tc2.log
grep -E 'deliver-(arm32|aarch64|riscv64)' build/tree-coverage.log

