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
    # one bench-only (no tests registered -> not a gap).  Names must match the
    # gate's "build-*" glob, otherwise the fixture is never checked and the
    # selftest would pass vacuously (round 461: all four fixtures were named
    # without the prefix, so every check above was a no-op).
    FIX="${WORK}/tree-coverage-fixture"
    rm -rf "$FIX"
    mkdir -p "$FIX"

    mk() { # mk <name> <mode: good|none|empty|notests>
        d="$FIX/build-$1"
        mkdir -p "$d/Testing/Temporary"
        printf 'CMAKE_HOME_DIRECTORY:INTERNAL=%s\n' "$ROOT" > "$d/CMakeCache.txt"
        case "$2" in
            good)
                printf '1/1 Test: foo ... Passed\n' > "$d/Testing/Temporary/LastTest.log"
                printf 'subdirs("tests")\nadd_test(foo true)\n' > "$d/CTestTestfile.cmake" ;;
            empty)
                : > "$d/Testing/Temporary/LastTest.log"
                printf 'subdirs("tests")\nadd_test(foo true)\nadd_test(bar true)\nadd_test(baz true)\n' > "$d/CTestTestfile.cmake" ;;
            none)
                printf 'subdirs("tests")\nadd_test(foo true)\nadd_test(bar true)\n' > "$d/CTestTestfile.cmake" ;;
            notests)
                : > "$d/CTestTestfile.cmake" ;;
        esac
        # The fixture needs its own tests/ subdir, otherwise ctest walks up to
        # the parent tree, finds a stale/empty LastTest.log there and overwrites
        # the fixture log with a zero-record shell (round 461: that made the
        # "healthy" fixture report 0 records).
        mkdir -p "$d/tests"
    }

    mk healthy good
    mk neverrun none
    mk emptylog empty
    mk benchonly notests

    # ctest -N (which the gate runs to count registered tests) rewrites
    # Testing/Temporary/LastTest.log with a zero-record shell, so the fixture
    # log is restored by a ctest wrapper right after the count and before the
    # gate reads the log (round 461: without this the "healthy" fixture log was
    # replaced by an empty shell and the selftest could not tell a real run
    # from an empty log -- it passed vacuously).
    restore_logs() {
        printf '1/1 Test: foo ... Passed\n' > "$FIX/build-healthy/Testing/Temporary/LastTest.log"
        : > "$FIX/build-emptylog/Testing/Temporary/LastTest.log"
    }

    SHIM="${WORK}/tree-coverage-ctest-shim"
    mkdir -p "$SHIM"
    cat > "$SHIM/ctest" <<'EOF'
#!/usr/bin/env bash
# Minimal ctest shim used only by this selftest: -N prints the registered
# test count without touching LastTest.log (the real ctest -N rewrites it
# with a zero-record shell, which is exactly what round 461 had to work
# around).  Anything else delegates to the real ctest.
real=/usr/bin/ctest
if [ "${1:-}" = "-N" ]; then
    n=$(grep -cE '^[[:space:]]*add_test[[:space:]]*\(' \
        "$(pwd)/CTestTestfile.cmake" 2>/dev/null || true)
    printf 'Total Tests: %s\n' "${n:-0}"
    exit 0
fi
exec "$real" "$@"
EOF
    chmod +x "$SHIM/ctest"
    restore_logs
    out=$(PATH="$SHIM:$PATH" "$ROOT/scripts/check-tree-coverage.sh" --root "$FIX" 2>&1)
    rc=$?
    echo "$out"

    fail=0
    [ "$rc" -eq 1 ] || { echo "SELFTEST FAIL: expected rc=1, got $rc"; fail=1; }
    echo "$out" | grep -q 'neverrun' || { echo "SELFTEST FAIL: neverrun not reported"; fail=1; }
    echo "$out" | grep -q 'emptylog' || { echo "SELFTEST FAIL: emptylog not reported"; fail=1; }
    echo "$out" | grep -q 'GAP.*healthy' && { echo "SELFTEST FAIL: healthy reported as a gap"; fail=1; }
    echo "$out" | grep -qE '(GAP|OK).*benchonly' && { echo "SELFTEST FAIL: bench-only reported as a gap"; fail=1; }
    echo "$out" | grep -q 'OK.*healthy' || { echo "SELFTEST FAIL: healthy not reported OK"; fail=1; }
    echo "$out" | grep -q 'NOTESTS.*benchonly' || { echo "SELFTEST FAIL: bench-only not reported NOTESTS"; fail=1; }

    # Mutation: an empty log is not a run -- removing the "recorded" test from a
    # healthy tree must make it a gap.  restore_logs first so the mutation is
    # the only difference from the healthy state.
    restore_logs
    : > "$FIX/build-healthy/Testing/Temporary/LastTest.log"
    PATH="$SHIM:$PATH" "$ROOT/scripts/check-tree-coverage.sh" --root "$FIX" >/dev/null 2>&1
    [ $? -eq 1 ] || { echo "SELFTEST FAIL: mutation (valid log) still rc!=1"; fail=1; }
    restore_logs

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
    # Count registered tests from the CTestTestfile tree instead of running
    # `ctest -N`: ctest rewrites Testing/Temporary/LastTest.log on every
    # invocation (including -N), which would erase the very evidence this gate
    # reads (round 461).  add_test() entries are the authority for "registered".
    n=$(find "$d" -name CTestTestfile.cmake -print0 2>/dev/null \
        | xargs -0 grep -hE '^[[:space:]]*add_test[[:space:]]*\(' 2>/dev/null \
        | wc -l)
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
    recorded=$(grep -cE '^[0-9]+/[0-9]+ Test: ' "$lt" 2>/dev/null || true)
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
