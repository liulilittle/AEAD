#!/usr/bin/env bash
# Gate: every tracked script must be executable by the interpreter its own
# shebang names, and the shebang must agree with the file extension.
#
# Why this exists
# ---------------
# scripts/check-doc-gates.sh dispatches on the extension: `*.py` -> python3,
# everything else -> bash.  That dispatcher is correct only if the file's name
# tells the truth about its language.  Nothing enforced that, and the SP248
# record copy of the pair-consistency gate was Python source under a .sh name:
#   * `bash -n` reports `line 15: syntax error near unexpected token '('`;
#   * running it under bash does not fail, it hangs (killed at 60 s, rc=124),
#     because bash keeps waiting on a construct it will never close.
# A hang is worse than a failure: a gate set that includes such a file stops
# progressing instead of reporting.  The same file also ran correctly as
# Python, so the defect was invisible to every existing test.
#
# Which files count as scripts
# ----------------------------
# A tracked file under scripts/ is a script when its extension is one of
# .sh/.py/.bat/.ps1, or when it starts with "#!".  Everything else (data,
# model output, C sources under scripts/floor-model/) is not a script and is
# skipped -- that is a positive rule, not a hand-maintained exclusion list.
#
# What is checked
#   1. The extension agrees with the shebang language.
#   2. The named interpreter can parse the file (`bash -n`, py_compile).
# .bat/.ps1 have no parser available here; they are exempt from (2) only.
#
# Exit status: 0 all checks pass, 1 at least one failed.
set -uo pipefail
cd "$(dirname "$0")/.." || exit 1

fail=0
checked=0

report() {
    printf 'FAIL %s: %s\n' "$1" "$2" >&2
    fail=1
}

for f in $(git ls-files 'scripts/*' 2>/dev/null); do
    [ -f "$f" ] || continue
    ext=${f##*.}
    first=$(head -1 "$f" 2>/dev/null || true)

    case "$ext" in
        sh|py|bat|ps1) : ;;
        *)
            case "$first" in
                '#!'*) report "$f" "starts with a shebang but has extension '$ext'; rename it to match its language" ;;
            esac
            continue
            ;;
    esac

    checked=$((checked + 1))

    # ---- extension vs shebang agreement -----------------------------------
    case "$ext:$first" in
        sh:'#!/usr/bin/env bash'|sh:'#!/bin/bash'|sh:'#!/usr/bin/env sh'|sh:'#!/bin/sh') : ;;
        sh:'#!/usr/bin/env python3'|sh:'#!/usr/bin/env python'|sh:'#!/usr/bin/python3')
            report "$f" 'is named .sh but its shebang is Python; the extension dispatcher in scripts/check-doc-gates.sh would run it under bash'
            continue ;;
        sh:*)
            report "$f" "carries an unrecognised shell shebang: $first"
            continue ;;
        py:'#!/usr/bin/env python3'|py:'#!/usr/bin/env python'|py:'#!/usr/bin/python3') : ;;
        py:'#!/usr/bin/env bash'|py:'#!/bin/bash'|py:'#!/bin/sh')
            report "$f" 'is named .py but its shebang is a shell; the extension dispatcher would run it under python3'
            continue ;;
        py:*)
            # Python files without a shebang are fine as long as python3 can
            # compile them (scripts/check-no-allocation.py is such a file).
            if ! python3 -m py_compile "$f" 2>/dev/null; then
                report "$f" 'python3 cannot compile it'
            fi
            continue ;;
        bat:*|ps1:*) : ;;
    esac

    # ---- interpreter can actually parse it -------------------------------
    case "$ext" in
        sh)
            if ! err=$(bash -n "$f" 2>&1); then
                report "$f" "bash -n rejects it: $(printf '%s' "$err" | head -2 | tr '\n' ' ')"
            fi
            ;;
        py)
            if ! python3 -m py_compile "$f" 2>/dev/null; then
                report "$f" 'python3 cannot compile it'
            fi
            ;;
    esac
done

if [ "$checked" -eq 0 ]; then
    echo 'RESULT: FAIL -- no tracked scripts were found; the scan is not working' >&2
    exit 1
fi
if [ "$fail" -ne 0 ]; then
    echo "RESULT: FAIL -- at least one of $checked tracked scripts has a wrong or broken interpreter" >&2
    exit 1
fi
echo "RESULT: PASS -- $checked tracked scripts are executable by their declared interpreter"
exit 0
