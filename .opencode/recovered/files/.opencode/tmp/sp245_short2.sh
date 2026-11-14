#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp245-short.log"
: > "$LOG"

for a in riscv64 arm32 aarch64; do
  T="$ROOT/build-deliver-$a"
  LT="$T/Testing/Temporary/LastTest.log"
  reg=$(cd "$T" && ctest -N 2>/dev/null | sed -n 's/^Total Tests: //p' | tail -1)
  rec=$(grep -cE '^[0-9]+/[0-9]+ Test: ' "$LT" 2>/dev/null || echo 0)
  echo "=== $a: registered=$reg recorded=$rec ===" >> "$LOG"
  ( cd "$T" && ctest -N 2>/dev/null | sed -n 's/^ *Test *#[0-9][0-9]*: //p' | sort ) > "$ROOT/.opencode/tmp/reg.$a"
  grep -oE '^[0-9]+/[0-9]+ Test: [^ ]+' "$LT" 2>/dev/null | sed 's/.*Test: //' | sort > "$ROOT/.opencode/tmp/rec.$a"
  echo "  registered-only:" >> "$LOG"
  comm -23 "$ROOT/.opencode/tmp/reg.$a" "$ROOT/.opencode/tmp/rec.$a" | sed 's/^/    /' >> "$LOG"
done
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

