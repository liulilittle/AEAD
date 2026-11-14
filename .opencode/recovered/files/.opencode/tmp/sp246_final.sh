#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp246-final.log"
: > "$LOG"

echo "=== bash -n on all touched scripts ===" >> "$LOG"
for f in scripts/check-tree-coverage.sh scripts/sp5-tls-gate.sh scripts/tls-legacy-gate.sh scripts/test-async-usability.sh scripts/test-tls-asio.sh; do
  bash -n "$f" && echo "  OK $f" >> "$LOG" || echo "  FAIL $f" >> "$LOG"
done

echo >> "$LOG"
echo "=== coverage gate selftest ===" >> "$LOG"
timeout 300 bash scripts/check-tree-coverage.sh --selftest > build/sp246-st.log 2>&1
echo "  rc=$?" >> "$LOG"
tail -1 build/sp246-st.log >> "$LOG"

echo >> "$LOG"
echo "=== real coverage gate ===" >> "$LOG"
timeout 300 bash scripts/check-tree-coverage.sh > build/sp246-tc5.log 2>&1
echo "  rc=$?" >> "$LOG"
tail -1 build/sp246-tc5.log >> "$LOG"
echo "  trees checked: $(grep -oE '[0-9]+ test-bearing' build/tree-coverage.log)" >> "$LOG"
grep -E '^GAP|^PARTIAL' build/tree-coverage.log | sed 's/^/  /' >> "$LOG"
echo "  (no GAP/PARTIAL above = clean)" >> "$LOG"

echo >> "$LOG"
echo "=== exclusion markers present ===" >> "$LOG"
for d in build/sp5-tls build/tls-legacy-fix build/async-usability build/sp5b-asio build-deliver-riscv64; do
  M="$d/Testing/Temporary/excluded-tests.txt"
  [ -f "$M" ] && echo "  $d: $(sed -n 's/^excluded=//p' "$M" | wc -w) name(s)" >> "$LOG" || echo "  $d: (none)" >> "$LOG"
done
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

