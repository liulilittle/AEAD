#!/usr/bin/env bash
# Aggregates the documentation/code consistency gates into one build-all stage.
#
# Each sub-gate is run in order.  A failing gate does NOT stop the run: the
# remaining gates still execute so one report shows every problem, and the
# aggregate exits non-zero if any gate failed (build-all's run_stage turns that
# into a FAILED stage).  The `fail` flag is the single authority on the exit
# status -- the per-gate `|| fail=1` assignments feed it, and the final block
# is the only place that reads it.
set -uo pipefail
cd "$(dirname "$0")/.." || exit 1

GATES=(
    check-macro-shifts.py
    check-internal-comments.py
    check-doc-api-comments.py
    check-doc-field-comments.py
    check-doc-enum-comments.py
    check-doc-orphans.py
    check-doc-typedefs.py
    check-doc-enums.py
    check-doc-enum-tables.py
    check-doc-table-shape.py
    check-doc-public-names.py
    check-doc-platform-counts.py
    check-doc-test-count.py
    check-doc-qemu-models.py
    check-doc-digest-count.py
    check-doc-oracle-count.py
    check-doc-cxx-counts.py
    check-doc-structs.py
    check-doc-signatures.py
    check-doc-pair-consistency.py
    check-doc-args.py
    check-doc-values.py
    check-doc-commands.py
    check-doc-macro-values.py
    check-doc-macro-usage.py
    check-header-self-containment.sh
    check-script-interpreter.sh
    check-usage-flags.sh
    check-no-allocation.py
    check-doc-snippets.sh
)

fail=0
for g in "${GATES[@]}"; do
    printf '\n=== gate: %s ===\n' "$g"
    if [ "${g##*.}" = "py" ]; then
        python3 "scripts/$g" || fail=1
    elif [ "$g" = "check-doc-snippets.sh" ]; then
        # --run executes the snippets that have a main(), so a documented
        # example that compiles but crashes (or returns non-zero) also fails
        # the gate.  Round 751: the gate was compile-only, which let a broken
        # example through as long as it still linked.  The per-snippet timeout
        # keeps a documented infinite loop from wedging build-all's stage.
        bash "scripts/$g" --run --run-timeout 60 || fail=1
    else
        bash "scripts/$g" || fail=1
    fi
done

if [ "$fail" -ne 0 ]; then
    printf '\nRESULT: FAIL -- at least one documentation/code gate failed\n'
    exit 1
fi
printf '\nRESULT: PASS -- all %d documentation/code gates passed\n' "${#GATES[@]}"
exit 0
