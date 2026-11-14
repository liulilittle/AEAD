#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp245-diff.log"
: > "$LOG"

# Enumerate registered tests WITHOUT ctest -N (which clobbers): read the
# CTestTestfile.cmake chain directly.
for a in riscv64 arm32 aarch64; do
  T="$ROOT/build-deliver-$a"
  LT="$T/Testing/Temporary/LastTest.log"
  echo "=== $a ===" >> "$LOG"
  # registered names from CTestTestfile.cmake (add_test lines)
  grep -rhoE 'add_test\(\s*[A-Za-z0-9_-]+' "$T/tests" 2>/dev/null | sed 's/.*add_test(\s*//' | sort -u > "$ROOT/.opencode/tmp/reg2.$a"
  grep -oE '^[0-9]+/[0-9]+ Test: [^ ]+' "$LT" 2>/dev/null | sed 's/.*Test: //' | sort -u > "$ROOT/.opencode/tmp/rec2.$a"
  echo "  registered(from cmake)=$(wc -l < "$ROOT/.opencode/tmp/reg2.$a")  recorded=$(wc -l < "$ROOT/.opencode/tmp/rec2.$a")" >> "$LOG"
  echo "  registered-but-not-recorded:" >> "$LOG"
  comm -23 "$ROOT/.opencode/tmp/reg2.$a" "$ROOT/.opencode/tmp/rec2.$a" | sed 's/^/    /' >> "$LOG"
done
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

