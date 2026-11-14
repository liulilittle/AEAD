#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp245-short.log
: > "$LOG"

for a in riscv64 arm32 aarch64; do
  T="build-deliver-$a"
  LT="$T/Testing/Temporary/LastTest.log"
  reg=$(cd "$T" && ctest -N 2>/dev/null | sed -n 's/^Total Tests: //p' | tail -1)
  rec=$(grep -cE '^[0-9]+/[0-9]+ Test: ' "$LT" 2>/dev/null || echo 0)
  echo "=== $a: registered=$reg recorded=$rec ===" >> "$LOG"
  # Which registered name has no record?
  cd "$T"
  ctest -N 2>/dev/null | sed -n 's/^ *Test *#[0-9][0-9]*: //p' | sort > /tmp/reg.$a 2>/dev/null || true
  grep -oE '^[0-9]+/[0-9]+ Test: [^ ]+' "$LT" 2>/dev/null | sed 's/.*Test: //' | sort > /tmp/rec.$a 2>/dev/null || true
  echo "  registered-only:" >> "$LOG"
  comm -23 /tmp/reg.$a /tmp/rec.$a | sed 's/^/    /' >> "$LOG"
  echo "  recorded-only:" >> "$LOG"
  comm -13 /tmp/reg.$a /tmp/rec.$a | sed 's/^/    /' >> "$LOG"
  cd /mnt/f/AEAD
done
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

