#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp240-premise.log
: > "$LOG"
T=build/wsl-release-native
echo "=== BEFORE: full suite record ===" >> "$LOG"
grep -cE '^[0-9]+/[0-9]+ Test: ' "$T/Testing/Temporary/LastTest.log" >> "$LOG" 2>&1 || echo "  (no log)" >> "$LOG"

echo "=== simulate: ctest -R <one test> (partial invocation) ===" >> "$LOG"
( cd "$T" && ctest -R '^floor_model$' >/dev/null 2>&1 )
echo "  rc=$?" >> "$LOG"
echo "  recorded now: $(grep -cE '^[0-9]+/[0-9]+ Test: ' "$T/Testing/Temporary/LastTest.log" 2>/dev/null || echo 0)" >> "$LOG"

echo "=== gate verdict on the partial state ===" >> "$LOG"
timeout 300 bash scripts/check-tree-coverage.sh 2>&1 | tail -4 >> "$LOG"
echo "  gate rc=${PIPESTATUS[0]}" >> "$LOG"
echo "=== PREMISE END (state left PARTIAL on purpose) ===" >> "$LOG"

