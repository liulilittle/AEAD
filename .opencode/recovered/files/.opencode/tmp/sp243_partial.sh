#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp243-partial.log
: > "$LOG"

echo "=== which tree is partial ===" >> "$LOG"
grep -E 'PARTIAL|GAP' build/sp243-tc.log >> "$LOG"

echo >> "$LOG"
echo "=== which build dir did the gate use? ===" >> "$LOG"
grep -m1 'build directory:' build/perf-floor-gate/REPORT.md >> "$LOG"

echo >> "$LOG"
echo "=== that tree's LastTest.log record count ===" >> "$LOG"
T=$(grep -m1 'build directory:' build/perf-floor-gate/REPORT.md | sed 's/.*`//; s/`.*//')
echo "  tree=$T" >> "$LOG"
echo "  recorded=$(grep -cE '^[0-9]+/[0-9]+ Test: ' "$T/Testing/Temporary/LastTest.log" 2>/dev/null || echo 0)" >> "$LOG"
echo "  registered=$(cd "$T" && ctest -N 2>/dev/null | sed -n 's/^Total Tests: //p' | tail -1)" >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

