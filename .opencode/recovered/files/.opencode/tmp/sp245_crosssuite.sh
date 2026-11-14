#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp245-crosssuite.log
: > "$LOG"

# qemu-cross-suite runs ONE full ctest per arch (not -N/-R), so the record it
# leaves is complete.  Verify on a real cross tree.
for T in build-deliver-riscv64 build-deliver-arm32 build-deliver-aarch64; do
  [ -d "$T" ] || { echo "  (skip, absent: $T)" >> "$LOG"; continue; }
  LT="$T/Testing/Temporary/LastTest.log"
  echo "=== $T ===" >> "$LOG"
  echo "  registered=$(cd "$T" && ctest -N 2>/dev/null | sed -n 's/^Total Tests: //p' | tail -1)" >> "$LOG"
  echo "  recorded=$(grep -cE '^[0-9]+/[0-9]+ Test: ' "$LT" 2>/dev/null || echo 0)" >> "$LOG"
  sha256sum "$LT" 2>/dev/null | sed 's/^/  /' >> "$LOG"
done
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

