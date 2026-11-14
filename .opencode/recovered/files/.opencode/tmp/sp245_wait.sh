#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
sleep 200
for a in riscv64 arm32 aarch64; do
  echo "--- $a:"
  tail -2 "build/sp245-$a.log" 2>/dev/null
done
echo "--- records:"
for a in riscv64 arm32 aarch64; do
  LT="build-deliver-$a/Testing/Temporary/LastTest.log"
  echo "  $a recorded=$(grep -cE '^[0-9]+/[0-9]+ Test: ' "$LT" 2>/dev/null || echo 0)"
done

