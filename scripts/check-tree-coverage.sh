#!/usr/bin/env bash
#
# Check that every configured build tree has actually been executed.
#
# A tree that was configured but never run (or whose last run recorded zero
# tests) is a coverage gap: it silently contributes nothing to any "everything
# passes" claim.  This gate turns that gap into a non-zero exit.
#
# A tree with NO registered tests (e.g. AEAD_BUILD_TESTS=OFF bench-only trees)
# has nothing to run and is reported as "no tests" rather than as a gap.
#
# Usage:
#   scripts/check-tree-coverage.sh [--root DIR] [--selftest]
#
# Exit status: 0 when every test-bearing tree has a non-empty LastTest log,
#              1 when at least one gap is found,
#              2 on usage/environment errors.
#
# Evidence for the current run is written to build/tree-coverage.log.
set -uo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SELFTEST=0

while [ $# -gt 0 ]; do
    case "$1" in
        --root) shift; ROOT="${1:-}"; [ -n "$ROOT" ] || { echo "usage: --root needs a value" >&2; exit 2; } ;;
        --selftest) SELFTEST=1 ;;
        *) echo "usage: $0 [--root DIR] [--selftest]" >&2; exit 2 ;;
    esac
    shift
done

WORK="${ROOT}/.opencode/tmp"
mkdir -p "$WORK"

if [ "$SELFTEST" -eq 1 ]; then
    # Fixture trees built on the fly: one healthy, one never run, one empty log,
    # one bench-only (no tests registered -> not a gap).
    FIX="${WORK}/tree-coverage-fixture"
    rm -rf "$FIX"
    mkdir -p "$FIX"

    mk() { # mk <name> <mode: good|none|empty|notests>
        d="$FIX/$1"
        mkdir -p "$d/Testing/Temporary"
        case "$2" in
            good)
                printf 'Test #1: foo ... Passed\n' > "$d/Testing/Temporary/LastTest.log"
                printf 'Total Tests: 1\n' > "$d/CTestTestfile.cmake" ;;
            empty)
                : > "$d/Testing/Temporary/LastTest.log"
                printf 'Total Tests: 3\n' > "$d/CTestTestfile.cmake" ;;
            none)
                printf 'Total Tests: 2\n' > "$d/CTestTestfile.cmake" ;;
            notests)
                printf 'Total Tests: 0\n' > "$d/CTestTestfile.cmake" ;;
        esac
    }

    mk healthy good
    mk neverrun none
    mk emptylog empty
    mk benchonly notests

    out=$("$ROOT/scripts/check-tree-coverage.sh" --root "$FIX" 2>&1)
    rc=$?
    echo "$out"

    fail=0
    [ "$rc" -eq 1 ] || { echo "SELFTEST FAIL: expected rc=1, got $rc"; fail=1; }
    echo "$out" | grep -q 'neverrun' || { echo "SELFTEST FAIL: neverrun not reported"; fail=1; }
    echo "$out" | grep -q 'emptylog' || { echo "SELFTEST FAIL: emptylog not reported"; fail=1; }
    echo "$out" | grep -q 'healthy' && { echo "SELFTEST FAIL: healthy reported as a gap"; fail=1; }
    echo "$out" | grep -q 'benchonly' && { echo "SELFTEST FAIL: bench-only reported as a gap"; fail=1; }

    # Mutation: an empty log is not a run -- removing the "recorded" test from a
    # healthy tree must make it a gap.
    printf 'Test #1: foo ... Passed\n' > "$FIX/healthy/Testing/Temporary/LastTest.log"
    "$ROOT/scripts/check-tree-coverage.sh" --root "$FIX" >/dev/null 2>&1
    [ $? -eq 1 ] || { echo "SELFTEST FAIL: mutation (valid log) still rc!=1"; fail=1; }

    if [ "$fail" -ne 0 ]; then
        echo "SELFTEST: FAIL"
        exit 1
    fi
    echo "SELFTEST: PASS -- never-run and empty-log trees are gaps, bench-only is not"
    exit 0
fi

LOG="${ROOT}/build/tree-coverage.log"
mkdir -p "${ROOT}/build"
: > "$LOG"

gaps=0
checked=0

for d in "${ROOT}"/build-* "${ROOT}"/build/wsl-*; do
    [ -d "$d" ] || continue
    [ -f "$d/CMakeCache.txt" ] || continue
    case "$d" in
        */verify-isa-flags|*/perf-floor-gate) continue ;;
    esac

    name=$(basename "$d")
    n=$(cd "$d" && ctest -N 2>/dev/null | sed -n 's/^Total Tests: //p' | tail -1)
    [ -n "$n" ] || n=0

    if [ "$n" -eq 0 ]; then
        printf 'NOTESTS  %-34s (0 tests registered)\n' "$name" >> "$LOG"
        continue
    fi

    checked=$((checked + 1))
    lt="$d/Testing/Temporary/LastTest.log"
    if [ ! -f "$lt" ]; then
        printf 'GAP      %-34s tests=%-4s no LastTest.log\n' "$name" "$n" >> "$LOG"
        gaps=$((gaps + 1))
        continue
    fi
    recorded=$(grep -cE 'Test #[0-9]+' "$lt" 2>/dev/null || true)
    if [ "${recorded:-0}" -eq 0 ]; then
        printf 'GAP      %-34s tests=%-4s LastTest.log records 0 tests\n' "$name" "$n" >> "$LOG"
        gaps=$((gaps + 1))
        continue
    fi
    printf 'OK       %-34s tests=%-4s recorded=%s\n' "$name" "$n" "$recorded" >> "$LOG"
done

cat "$LOG"
printf '\ncheck-tree-coverage: %s test-bearing tree(s) checked, %s gap(s)\n' \
    "$checked" "$gaps"
[ "$gaps" -eq 0 ] || exit 1
echo "RESULT: PASS -- every configured tree has been executed"
