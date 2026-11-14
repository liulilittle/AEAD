#!/usr/bin/env bash
# SP340: verify the fixed run_stage captures rc correctly.
set -uo pipefail
FAILED_STAGES=()
KEEP_GOING=0
run_stage() {
    local name="$1"
    shift
    printf '== STAGE: %s\n' "${name}"
    "$@"
    rc=$?
    if [ "${rc}" -eq 0 ]; then
        printf '== STAGE OK: %s\n' "${name}"
        return 0
    fi
    FAILED_STAGES+=("${name} (rc=${rc})")
    printf '== STAGE FAILED: %s (rc=%d)\n' "${name}" "${rc}"
    if [ "${KEEP_GOING}" -eq 1 ]; then
        return 0
    fi
    exit "${rc}"
}
echo "=== passing stage ==="
run_stage "ok" true
echo "=== failing stage (exit 7) ==="
run_stage "failing" sh -c 'exit 7'
echo "not reached"

