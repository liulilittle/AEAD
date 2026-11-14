#!/usr/bin/env bash
# Aggregates the documentation/code consistency gates into one build-all stage.
#
# Each sub-gate is run in order; the first failure stops the stage (build-all's
# run_stage turns a non-zero exit into a FAILED stage).  This script exists so
# aggregate exits non-zero if any gate failed (build-all's run_stage turns that
# into a FAILED stage).  The `fail` flag is the single authority on the exit
# status -- the per-gate `|| fail=1` assignments feed it, and the final block
# is the only place that reads it.
set -uo pipefail
cd "$(dirname "$0")/.." || exit 1
    check-macro-shifts.py
    check-internal-comments.py
    check-doc-api-comments.py
    check-doc-field-comments.py
    check-doc-enum-comments.py
    check-doc-field-comments.py
    check-doc-enum-comments.py
    check-doc-orphans.py
    check-doc-typedefs.py
    check-doc-signatures.py
    check-doc-pair-consistency.py
    check-doc-signatures.py
    check-doc-pair-consistency.py
    check-doc-commands.py
    check-doc-macro-values.py
    check-doc-macro-usage.py
    check-header-self-containment.sh
    check-doc-macro-usage.py
    check-header-self-containment.sh
    ../tests/oracle/check_kat_coverage.sh
for g in "${GATES[@]}"; do
    printf '\n=== gate: %s ===\n' "$g"
    ../tests/oracle/check_kat_coverage.sh
        python3 "scripts/$g" || fail=1
    printf '\n=== gate: %s ===\n' "$g"
        python3 "scripts/$g" || fail=1
        python3 "scripts/$g" || fail=1
    printf '\n=== gate: %s ===\n' "$g"
        bash "scripts/$g" || fail=1
        python3 "scripts/$g" || fail=1
    printf '\nRESULT: FAIL -- at least one documentation/code gate failed\n'
        bash "scripts/$g" || fail=1
    printf '\nRESULT: FAIL -- at least one documentation/code gate failed\n'
printf '\nRESULT: PASS -- all %d documentation/code gates passed\n' "${#GATES[@]}"
    exit 1
printf '\nRESULT: PASS -- all %d documentation/code gates passed\n' "${#GATES[@]}"
printf '\nRESULT: PASS -- all %d documentation/code gates passed\n' "${#GATES[@]}"
    exit 1
fi
printf '\nRESULT: PASS -- all %d documentation/code gates passed\n' "${#GATES[@]}"
exit 0
