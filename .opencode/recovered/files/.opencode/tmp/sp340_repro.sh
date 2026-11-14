#!/usr/bin/env bash
# SP340: reproduce build-all.sh's run_stage with a failing stage.
set -uo pipefail
FAILED_STAGES=()
KEEP_GOING=0
run_stage() {
    local name="$1"
    shift
    printf '== STAGE: %s\n' "${name}"
    if "$@"; then
        printf '== STAGE OK: %s\n' "${name}"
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
run_stage "failing" sh -c 'exit 7'
echo "not reached"

