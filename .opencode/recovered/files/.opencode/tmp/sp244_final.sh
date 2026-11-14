#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp244-final.log
: > "$LOG"

echo "=== bash -n + selftest ===" >> "$LOG"
bash -n scripts/perf-floor-gate.sh && echo "  bash -n OK" >> "$LOG"
timeout 300 bash scripts/perf-floor-gate.sh --selftest > build/sp244-st.log 2>&1
echo "  selftest rc=$?" >> "$LOG"
tail -1 build/sp244-st.log >> "$LOG"

echo >> "$LOG"
echo "=== ctest call sites (must be exactly one, inside the wrapper) ===" >> "$LOG"
grep -c 'cd "\$BUILD" && ctest' scripts/perf-floor-gate.sh | sed 's/^/  count: /' >> "$LOG"

echo >> "$LOG"
echo "=== lasttest preservation assertions ===" >> "$LOG"
grep -E 'lasttest' build/sp244-st.log | head -5 >> "$LOG"

echo >> "$LOG"
echo "=== tree record + sha256 unchanged by the last gate run ===" >> "$LOG"
LT=build/wsl-release-native/Testing/Temporary/LastTest.log
echo "  recorded=$(grep -cE '^[0-9]+/[0-9]+ Test: ' "$LT")" >> "$LOG"
sha256sum "$LT" | sed 's/^/  /' >> "$LOG"

echo >> "$LOG"
echo "=== coverage gate ===" >> "$LOG"
timeout 300 bash scripts/check-tree-coverage.sh > build/sp244-tc.log 2>&1
echo "  rc=$?" >> "$LOG"
tail -1 build/sp244-tc.log >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

