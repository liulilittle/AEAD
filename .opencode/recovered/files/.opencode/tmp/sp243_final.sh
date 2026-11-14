#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp243-final.log
: > "$LOG"

echo "=== gate selftest ===" >> "$LOG"
timeout 300 bash scripts/perf-floor-gate.sh --selftest > build/sp243-st.log 2>&1
echo "  rc=$?" >> "$LOG"
tail -2 build/sp243-st.log >> "$LOG"

echo >> "$LOG"
echo "=== bash -n ===" >> "$LOG"
bash -n scripts/perf-floor-gate.sh && echo "  OK perf-floor-gate.sh" >> "$LOG"

echo >> "$LOG"
echo "=== latest gate report: backend tags ===" >> "$LOG"
grep -E '^\| `(sha-512|sha3-256|sha3-512|blake2b)` \|' build/perf-floor-gate/REPORT.md | \
  awk -F'|' '{ printf "  %-12s %s\n", $2, $3 }' >> "$LOG"

echo >> "$LOG"
echo "=== doc label table present ===" >> "$LOG"
grep -c 'public-api` | the library' docs/perf-floor-gate.md | sed 's/^/  hits: /' >> "$LOG"
grep -c 'auto(norm)` | fallback' docs/perf-floor-gate.md | sed 's/^/  fallback row hits: /' >> "$LOG"

echo >> "$LOG"
echo "=== tree coverage gate ===" >> "$LOG"
timeout 300 bash scripts/check-tree-coverage.sh > build/sp243-tc.log 2>&1
echo "  rc=$?" >> "$LOG"
tail -1 build/sp243-tc.log >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

