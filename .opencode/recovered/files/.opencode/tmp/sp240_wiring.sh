#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp240-wiring.log
: > "$LOG"

T=build/wsl-release-native
cp "$T/Testing/Temporary/LastTest.log" .opencode/tmp/sp240-lasttest.bak

# Reproduce build-all.sh's run_stage + summary logic verbatim (the only part
# under test) and drive it through the same stage-13 call.
FAILED_STAGES=()
PASSED_STAGES=()
KEEP_GOING=0
summary() {
    printf '== SUMMARY\n'
    local s
    for s in "${PASSED_STAGES[@]+"${PASSED_STAGES[@]}"}"; do printf '  PASS  %s\n' "${s}"; done
    for s in "${FAILED_STAGES[@]+"${FAILED_STAGES[@]}"}"; do printf '  FAIL  %s\n' "${s}"; done
}
run_stage() {
    local name="$1"; shift
    printf '== STAGE: %s\n' "${name}"
    if "$@"; then
        PASSED_STAGES+=("${name}"); printf '== STAGE OK: %s\n' "${name}"; return 0
    fi
    local rc=$?
    FAILED_STAGES+=("${name} (rc=${rc})")
    printf '== STAGE FAILED: %s (rc=%d)\n' "${name}" "${rc}"
    if [ "${KEEP_GOING}" -eq 1 ]; then return 0; fi
    summary; exit "${rc}"
}

echo "=== truncate $T to a partial record ===" >> "$LOG"
printf '1/124 Test: floor_model ... Passed\n' > "$T/Testing/Temporary/LastTest.log"
echo "  recorded=$(grep -cE '^[0-9]+/[0-9]+ Test: ' "$T/Testing/Temporary/LastTest.log")" >> "$LOG"

echo "=== run_stage 'tree coverage gate' (the exact stage-13 call) ===" >> "$LOG"
run_stage "tree coverage gate" ./scripts/check-tree-coverage.sh > build/sp240-wiring-red.log 2>&1
echo "  rc=$? (expect 1)" >> "$LOG"
tail -2 build/sp240-wiring-red.log >> "$LOG"

echo "=== restore the record ===" >> "$LOG"
cp .opencode/tmp/sp240-lasttest.bak "$T/Testing/Temporary/LastTest.log"
echo "  recorded=$(grep -cE '^[0-9]+/[0-9]+ Test: ' "$T/Testing/Temporary/LastTest.log")" >> "$LOG"

echo "=== re-run: must PASS ===" >> "$LOG"
run_stage "tree coverage gate" ./scripts/check-tree-coverage.sh > build/sp240-wiring-green.log 2>&1
echo "  rc=$? (expect 0)" >> "$LOG"
tail -2 build/sp240-wiring-green.log >> "$LOG"
echo "=== DONE ===" >> "$LOG"

