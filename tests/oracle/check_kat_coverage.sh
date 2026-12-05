#!/bin/bash
# check_kat_coverage.sh -- mechanical gate: every KAT header that
# verify_kats.c includes must also have its *_COUNT macro used in a loop.
#
# This is the gate that catches "header included but never iterated", which
# would make verify_kats report a green OK count while silently skipping whole
# vector files.
#
# Usage: tests/oracle/check_kat_coverage.sh
# Exit:  0 = every included header is iterated, 1 = a header is orphaned.
set -u
cd "$(dirname "$0")" || exit 2

VERIFY=verify_kats.c
fail=0
checked=0

if [ ! -f "$VERIFY" ]; then
    echo "FAIL: $VERIFY not found" >&2
    exit 1
fi

# 1. every kat_*.h in ../vectors must be #included by verify_kats.c
#
# An unmatched glob expands to the literal pattern, which would make the loop
# report "kat_*.h exists but is not #included" when in fact no header exists at
# all -- a misleading message that hides the real problem (wrong directory or
# an empty vectors tree).  Collect the headers first and fail closed if none.
KAT_HEADERS=$(ls ../vectors/kat_*.h 2>/dev/null || true)
if [ -z "$KAT_HEADERS" ]; then
    echo "FAIL: no ../vectors/kat_*.h found; the scan is not working" >&2
    echo "COVERAGE FAIL"
    exit 1
fi

for header in $KAT_HEADERS; do
    base=$(basename "$header")
    if ! grep -q "^#include \"$base\"" "$VERIFY"; then
        echo "FAIL: $base exists but is not #included by $VERIFY"
        fail=1
    fi
done

# 2. every included header must contribute a *_COUNT macro, and that macro
#    must appear inside a for-loop bound (i.e. actually drive iteration)
for header in $KAT_HEADERS; do
    base=$(basename "$header")
    grep -q "^#include \"$base\"" "$VERIFY" || continue
    # the generated macro name is the upper-cased array name; derive it from
    # the header instead of guessing
    macro=$(grep -o '#define [A-Z0-9_]*_COUNT' "$header" | head -1 | awk '{print $2}')
    if [ -z "$macro" ]; then
        echo "FAIL: $base has no *_COUNT macro"
        fail=1
        continue
    fi
    if ! grep -q "for (i = 0; i < $macro; i++)" "$VERIFY"; then
        echo "FAIL: $base is included but $macro is never iterated in $VERIFY"
        fail=1
        continue
    fi
    checked=$((checked + 1))
    echo "ok   $base -> $macro"
done

# 3. the reverse direction: no *_COUNT loop may reference a header that is not
#    included (guards against typos and stale code)
for macro in $(grep -o 'i < KAT_[A-Z0-9_]*_COUNT' "$VERIFY" | awk '{print $3}' | sort -u); do
    if ! grep -q "#define $macro" ../vectors/*.h; then
        echo "FAIL: $VERIFY loops over $macro but no header defines it"
        fail=1
    fi
done

echo "headers iterated: $checked"
if [ "$fail" -ne 0 ]; then
    echo "COVERAGE FAIL"
    exit 1
fi
# A run that iterated zero headers proves nothing: every header missing its
# include, or a verify_kats.c that no longer contains the loops, produces this
# state and would otherwise report COVERAGE OK.  The caller is build-all, which
# reads only the exit status.
if [ "$checked" -eq 0 ]; then
    echo "FAIL: no header was checked at all; the scan is not working" >&2
    echo "COVERAGE FAIL"
    exit 1
fi
echo "COVERAGE OK"
exit 0
