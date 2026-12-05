#!/usr/bin/env bash
# Gate: a script's usage text must not advertise flags its argument parser does
# not implement, and must not claim options the code ignores.
#
# Why
# ---
# scripts/oracle-diff.sh's usage listed `--jobs 4`, but the argument parser
# (case block) has no --jobs branch, so the flag exits 2 as "unknown
# argument". A reader following the usage gets a guaranteed failure. This is
# the same class as a wrong shebang or a stale count: the documentation of a
# script's own interface is part of its contract, and it was unguarded.
#
# Method: parse the Usage examples for ` --flag` tokens, then check each
# appears in the case/if argument parser. A flag only in prose but not in the
# usage examples is not a problem; a flag in the usage but not in the parser
# is a defect. Both files are read from the script itself, so no list can drift.
set -uo pipefail
cd "$(dirname "$0")/.." || exit 1

fail=0
check() {
    local script="$1"
    [ -f "$script" ] || { echo "FAIL missing: $script" >&2; fail=1; return; }

    # Flags shown in Usage example lines (lines starting with '#   scripts/').
    local usage_flags
    usage_flags=$(grep -E '^# *scripts/.*' "$script" \
        | grep -oE '\-\-[a-z0-9][a-z0-9-]*' | sort -u)

    # Flags handled by the parser: the case/if branches on "$1"/"$1" style.
    local parser_flags
    parser_flags=$(grep -oE '\-\-[a-z0-9][a-z0-9-]*\)' "$script" \
        | tr -d ')' | sort -u)

    local missing
    missing=$(comm -23 <(printf '%s\n' "$usage_flags" | grep .) <(printf '%s\n' "$parser_flags" | grep .))
    if [ -n "$missing" ]; then
        while IFS= read -r f; do
            echo "FAIL $script: usage advertises '$f' but the parser has no branch" >&2
            fail=1
        done <<< "$missing"
    else
        echo "  ok   $script: usage flags all implemented"
    fi
}

check scripts/oracle-diff.sh

if [ "$fail" -ne 0 ]; then
    echo "RESULT: FAIL -- a usage flag is not implemented" >&2
    exit 1
fi
echo "RESULT: PASS -- all usage flags are implemented"
