#!/usr/bin/env bash
# SP340: does run_stage correctly capture a failing stage's rc?
set -uo pipefail
FAILED_STAGES=()
KEEP_GOING=0
run_stage() {
    local name="$1"
    shift
    if "$@"; then
        return 0
    fi
    rc=$?
    FAILED_STAGES+=("${name} (rc=${rc})")
    printf '== STAGE FAILED: %s (rc=%d)\n' "${name}" "${rc}"
    if [ "${KEEP_GOING}" -eq 1 ]; then
        return 0
    fi
    exit "${rc}"
}
echo "=== failing stage (false) ==="
run_stage "test-false" false
echo "=== failing stage (exit 42) ==="
run_stage "test-42" sh -c 'exit 42'
echo "=== not reached ==="

