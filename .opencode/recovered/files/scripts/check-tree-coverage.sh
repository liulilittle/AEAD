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
        --root) shift; ROOT="${1:-}"; [ -n "$ROOT" ] || { echo "usage: --root needs a value" >&2; exit 2; } ;;
        --selftest) SELFTEST=1 ;;
        --warn-partial) WARN_PARTIAL=1 ;;
        *) echo "usage: $0 [--root DIR] [--selftest] [--warn-partial]" >&2; exit 2 ;;
    mk() { # mk <name> <ntests> <logmode: good|none|empty>
        d="$FIX/build-$1"
        mkdir -p "$d/Testing/Temporary"
        : > "$d/CMakeCache.txt"
WORK="${ROOT}/.opencode/tmp"
        mode="$3"
        {
if [ "$SELFTEST" -eq 1 ]; then
    # Fixture trees built on the fly: one healthy, one never run, one empty log,
    # one bench-only (no tests registered -> not a gap).
                printf 'add_test(NAME t%s COMMAND "${CMAKE_COMMAND}" -E echo)\n' "$i"
    rm -rf "$FIX"
        } > "$d/CTestTestfile.cmake"
        case "$mode" in
    mk() { # mk <name> <ntests> <logmode: good|none|empty>
        d="$FIX/build-$1"
                while [ "$i" -lt "$n" ]; do
                    i=$((i + 1))
                    printf '%s/%s Test: t%s ... Passed\n' "$i" "$n" "$i"
                done > "$d/Testing/Temporary/LastTest.log" ;;
            partial)
                printf '1/%s Test: t1 ... Passed\n' "$n" \
                    > "$d/Testing/Temporary/LastTest.log" ;;
                i=$((i + 1))
                printf 'add_test(t%s COMMAND "${CMAKE_COMMAND}" -E echo)\n' "$i"
            none) : ;;
        } > "$d/CTestTestfile.cmake"
        case "$mode" in
            good)
    mk healthy 1 good
                while [ "$i" -lt "$n" ]; do
                    i=$((i + 1))
                    printf '%s/%s Test: t%s ... Passed\n' "$i" "$n" "$i"
                done > "$d/Testing/Temporary/LastTest.log" ;;
            partial)
    out=$("$ROOT/scripts/check-tree-coverage.sh" --root "$FIX" 2>&1)
                    > "$d/Testing/Temporary/LastTest.log" ;;
            empty)
                : > "$d/Testing/Temporary/LastTest.log" ;;
            none) : ;;
    [ "$rc" -eq 1 ] || { echo "SELFTEST FAIL: expected rc=1, got $rc"; fail=1; }
    echo "$out" | grep -q '^GAP.*neverrun' || { echo "SELFTEST FAIL: neverrun not reported"; fail=1; }
    echo "$out" | grep -q '^GAP.*emptylog' || { echo "SELFTEST FAIL: emptylog not reported"; fail=1; }
    echo "$out" | grep -q '^GAP.*healthy' && { echo "SELFTEST FAIL: healthy reported as a gap"; fail=1; }
    echo "$out" | grep -q '^GAP.*benchonly' && { echo "SELFTEST FAIL: bench-only reported as a gap"; fail=1; }
    echo "$out" | grep -q '^NOTESTS.*benchonly' || { echo "SELFTEST FAIL: bench-only not reported as no-tests"; fail=1; }
    echo "$out" | grep -q '^PARTIAL.*partial' || { echo "SELFTEST FAIL: partial not reported as PARTIAL"; fail=1; }
    echo "$out" | grep -q '^OK.*healthy' || { echo "SELFTEST FAIL: healthy not reported as OK"; fail=1; }

    # Mutation: an empty log is not a run -- removing the "recorded" test from a
    # healthy tree must make it a gap.
    : > "$FIX/build-healthy/Testing/Temporary/LastTest.log"
    "$ROOT/scripts/check-tree-coverage.sh" --root "$FIX" >/dev/null 2>&1
    [ $? -eq 1 ] || { echo "SELFTEST FAIL: mutation (valid log) still rc!=1"; fail=1; }
    [ "$rc" -eq 1 ] || { echo "SELFTEST FAIL: expected rc=1, got $rc"; fail=1; }
    echo "$out" | grep -q '^GAP.*neverrun' || { echo "SELFTEST FAIL: neverrun not reported"; fail=1; }
    echo "$out" | grep -q '^GAP.*emptylog' || { echo "SELFTEST FAIL: emptylog not reported"; fail=1; }
    echo "$out" | grep -q '^GAP.*healthy' && { echo "SELFTEST FAIL: healthy reported as a gap"; fail=1; }
    echo "$out" | grep -q '^GAP.*benchonly' && { echo "SELFTEST FAIL: bench-only reported as a gap"; fail=1; }
    echo "$out" | grep -q '^NOTESTS.*benchonly' || { echo "SELFTEST FAIL: bench-only not reported as no-tests"; fail=1; }
    echo "$out" | grep -q '^PARTIAL.*partial' || { echo "SELFTEST FAIL: partial not reported as PARTIAL"; fail=1; }
    echo "$out" | grep -q '^OK.*healthy' || { echo "SELFTEST FAIL: healthy not reported as OK"; fail=1; }
    # The verdict line is what the exit status summarizes.  Without this assertion
    # Mutation 1: an empty log is not a run -- removing the "recorded" test from a
    # healthy tree must make it a gap.  Isolated in its own fixture so it cannot
    echo "$out" | grep -q '^RESULT: FAIL' || { echo "SELFTEST FAIL: verdict line does not report FAIL"; fail=1; }
    echo "$out" | grep -q '^RESULT: PASS' && { echo "SELFTEST FAIL: verdict line reports PASS"; fail=1; }
    echo "$out" | grep -q '^GAP.*emptylog' || { echo "SELFTEST FAIL: emptylog not reported"; fail=1; }
    echo "$out" | grep -q '^GAP.*healthy' && { echo "SELFTEST FAIL: healthy reported as a gap"; fail=1; }
    echo "$out" | grep -q '^GAP.*benchonly' && { echo "SELFTEST FAIL: bench-only reported as a gap"; fail=1; }
    echo "$out" | grep -q '^NOTESTS.*benchonly' || { echo "SELFTEST FAIL: bench-only not reported as no-tests"; fail=1; }
    echo "$out" | grep -q '^PARTIAL.*partial' || { echo "SELFTEST FAIL: partial not reported as PARTIAL"; fail=1; }
    echo "$out" | grep -q '^OK.*healthy' || { echo "SELFTEST FAIL: healthy not reported as OK"; fail=1; }
    [ $? -eq 1 ] || { echo "SELFTEST FAIL: --warn-partial waived a GAP"; fail=1; }
    # a mutant that turns the final FAIL back into PASS still exits 0 and the
    # Restore the fixture for mutation 2 (healthy included -- mutation 1 emptied
    echo "$out" | grep -q '^RESULT: FAIL' || { echo "SELFTEST FAIL: verdict line does not report FAIL"; fail=1; }
    echo "$out" | grep -q '^RESULT: PASS' && { echo "SELFTEST FAIL: verdict line reports PASS"; fail=1; }
    name=$(basename "$d")
    # Mutation 2: a documented exclusion must turn a short record into OK, and
    # an UNDOCUMENTED shortfall must stay PARTIAL.  Without this pair the
    # `ctest -N` CLOBBERS LastTest.log with an empty "Start/End testing" wrapper
    # even though it only lists tests.  Any tool that enumerates tests in a tree
    # Mutation 2: the partial fixture alone must decide the exit status.  With the
    # partial tree present the gate must fail; with it re-run to completeness the
    # same fixture must pass -- otherwise the gate would be vacuously green.
    n=$(grep -c '^add_test' "$FIX/build-partial/CTestTestfile.cmake")
        backup="${WORK}/lasttest-$$.bak"
    while [ "$i" -lt "$n" ]; do
        i=$((i + 1))
    n=$(cd "$d" && ctest -N 2>/dev/null | sed -n 's/^Total Tests: //p' | tail -1)
    done > "$FIX/build-partial/Testing/Temporary/LastTest.log"
    "$ROOT/scripts/check-tree-coverage.sh" --root "$FIX" >/dev/null 2>&1
    [ $? -eq 1 ] || { echo "SELFTEST FAIL: completed fixture tree still rc!=1 (another tree is broken)"; fail=1; }
    "$ROOT/scripts/check-tree-coverage.sh" --root "$FIX" --warn-partial >/dev/null 2>&1
    [ $? -eq 1 ] || { echo "SELFTEST FAIL: --warn-partial did not exit 0 on the completed tree"; fail=1; }

    # Mutation 3: --warn-partial must be an explicit, opt-in weakening, not the
    # default.  It reports the partial tree but exits 0; the default must fail.
    printf '1/%s Test: t1 ... Passed\n' "$n" > "$FIX/build-partial/Testing/Temporary/LastTest.log"
    "$ROOT/scripts/check-tree-coverage.sh" --root "$FIX" --warn-partial >/dev/null 2>&1
    [ $? -eq 0 ] || { echo "SELFTEST FAIL: --warn-partial did not exit 0"; fail=1; }
    "$ROOT/scripts/check-tree-coverage.sh" --root "$FIX" >/dev/null 2>&1
    [ $? -eq 1 ] || { echo "SELFTEST FAIL: default did not fail on a partial tree"; fail=1; }
        printf 'GAP      %-34s tests=%-4s no LastTest.log\n' "$name" "$n" >> "$LOG"
        gaps=$((gaps + 1))
        continue
    fi
    # LastTest.log records each case as "N/M Test: <name> ..." (the console shows
    # "Test #N:", the log does not -- matching the wrong shape silently counts 0).
    recorded=$(grep -cE '^[0-9]+/[0-9]+ Test: ' "$lt" 2>/dev/null || true)
    # Any ctest invocation overwrites LastTest.log -- `ctest -N`, `ctest -R one`
    # and a full run all leave only the LAST invocation behind.  So "recorded <
    # tests" means a full suite ran at some point but a later partial invocation
    # replaced the record; it is reported as PARTIAL, not as a never-run GAP.
    if [ "${recorded:-0}" -eq 0 ]; then
        printf 'GAP      %-34s tests=%-4s LastTest.log records 0 tests\n' "$name" "$n" >> "$LOG"
        gaps=$((gaps + 1))
    elif [ "${recorded:-0}" -lt "$n" ]; then
        printf 'PARTIAL  %-34s tests=%-4s recorded=%s (last invocation was partial)\n' \
            "$name" "$n" "$recorded" >> "$LOG"
for d in "${ROOT}"/build-* "${ROOT}"/build/wsl-*; do
    [ -d "$d" ] || continue
        printf 'OK       %-34s tests=%-4s recorded=%s\n' "$name" "$n" "$recorded" >> "$LOG"
    # its log on purpose, and the partial/neverrun/emptylog trees must not leak
        */verify-isa-flags|*/perf-floor-gate) continue ;;
    rm -rf "$FIX"
    mkdir -p "$FIX"
printf '\ncheck-tree-coverage: %s test-bearing tree(s) checked, %s gap(s), %s partial\n' \
    "$checked" "$gaps" "$partial"
[ "$gaps" -eq 0 ] || exit 1
    # Mutation 2: the partial fixture alone must decide the exit status.  With the
    echo "RESULT: PASS (no never-run tree; $partial tree(s) have a partial last record -- a later ctest -R/-N invocation replaced it)"
    # same fixture must pass -- otherwise the gate would be vacuously green.
    echo "RESULT: PASS -- every configured tree has been executed in full"
    [ -d "$d" ] || continue
    [ -f "$d/CMakeCache.txt" ] || continue
        i=$((i + 1))
        printf '%s/%s Test: t%s ... Passed\n' "$i" "$n" "$i"
    done > "$FIX/build-partial/Testing/Temporary/LastTest.log"
    "$ROOT/scripts/check-tree-coverage.sh" --root "$FIX" >/dev/null 2>&1
    [ $? -eq 0 ] || { echo "SELFTEST FAIL: completed fixture tree still rc!=0 (another tree is broken)"; fail=1; }
    "$ROOT/scripts/check-tree-coverage.sh" --root "$FIX" --warn-partial >/dev/null 2>&1
    [ $? -eq 0 ] || { echo "SELFTEST FAIL: --warn-partial did not exit 0 on the completed tree"; fail=1; }
    [ $? -eq 0 ] || { echo "SELFTEST FAIL: completed fixture tree still rc!=0 (another tree is broken)"; fail=1; }
    "$ROOT/scripts/check-tree-coverage.sh" --root "$FIX" --warn-partial >/dev/null 2>&1
    [ $? -eq 0 ] || { echo "SELFTEST FAIL: --warn-partial did not exit 0 on the completed tree"; fail=1; }
    # A gap-free fixture is required here: with a GAP present the gaps branch
    # decides the verdict before the partial branch is reached, so a mutant that
    # default.  It reports the partial tree but exits 0; the default must fail.
    printf '1/%s Test: t1 ... Passed\n' "$n" > "$FIX/build-partial/Testing/Temporary/LastTest.log"
    "$ROOT/scripts/check-tree-coverage.sh" --root "$FIX" --warn-partial >/dev/null 2>&1
    [ $? -eq 0 ] || { echo "SELFTEST FAIL: --warn-partial did not exit 0"; fail=1; }
    printf '1/%s Test: t1 ... Passed\n' "$n" > "$FIX/build-partial/Testing/Temporary/LastTest.log"
    [ $? -eq 1 ] || { echo "SELFTEST FAIL: default did not fail on a partial tree"; fail=1; }
    [ $? -eq 0 ] || { echo "SELFTEST FAIL: --warn-partial did not exit 0"; fail=1; }
    echo "$out" | grep -q '^RESULT: FAIL -- [0-9]* tree(s) have a partial last record' \
    [ $? -eq 1 ] || { echo "SELFTEST FAIL: default did not fail on a partial tree"; fail=1; }
    out=$( "$ROOT/scripts/check-tree-coverage.sh" --root "$FIX" 2>&1 )
    echo "$out" | grep -q '^RESULT: FAIL -- [0-9]* tree(s) have a partial last record' \
        || { echo "SELFTEST FAIL: partial-only verdict line not produced"; fail=1; }
        printf 'NOTESTS  %-34s (0 tests registered)\n' "$name" >> "$LOG"
    if [ "$fail" -ne 0 ]; then
    echo "SELFTEST: PASS -- never-run, empty-log and partial trees are failures, bench-only is not"
        exit 1
    checked=$((checked + 1))
    echo "SELFTEST: PASS -- never-run, empty-log and partial trees are failures, bench-only is not"
        printf 'GAP      %-34s tests=%-4s no LastTest.log\n' "$name" "$n" >> "$LOG"
        gaps=$((gaps + 1))
        continue
LOG="${ROOT}/build/tree-coverage.log"
    # LastTest.log records each case as "N/M Test: <name> ..." (the console shows
    # "Test #N:", the log does not -- matching the wrong shape silently counts 0).
    recorded=$(grep -cE '^[0-9]+/[0-9]+ Test: ' "$lt" 2>/dev/null || true)
    # Any ctest invocation overwrites LastTest.log -- `ctest -N`, `ctest -R one`
    # and a full run all leave only the LAST invocation behind.  So "recorded <
    # tests" means a full suite ran at some point but a later partial invocation
    # record that covers "registered minus documented exclusions" is a COMPLETE
        printf 'OK       %-34s tests=%-4s recorded=%s\n' "$name" "$n" "$recorded" >> "$LOG"
        printf 'GAP      %-34s tests=%-4s LastTest.log records 0 tests\n' "$name" "$n" >> "$LOG"
    # The expected count is derived from the record itself: every registered
    # name that the record did NOT cover must appear in the exclusion list,
        printf 'PARTIAL  %-34s tests=%-4s recorded=%s (last invocation was partial -- re-run the full suite)\n' \
printf '\ncheck-tree-coverage: %s test-bearing tree(s) checked, %s gap(s), %s partial\n' \
    "$checked" "$gaps" "$partial"
printf '\ncheck-tree-coverage: %s test-bearing tree(s) checked, %s gap(s), %s partial\n' \
        printf 'OK       %-34s tests=%-4s recorded=%s\n' "$name" "$n" "$recorded" >> "$LOG"
# Print the verdict line on EVERY path: a consumer that greps `RESULT:` must be
        echo "RESULT: PASS (--warn-partial: $partial tree(s) have a partial last record and must be re-run in full)"
if [ "$gaps" -gt 0 ]; then
    echo "RESULT: FAIL -- $gaps gap(s) and $partial partial last record(s); a later ctest -R/-N invocation replaces the full-run record"
    echo "RESULT: FAIL -- $gaps gap(s) and $partial partial last record(s); a later ctest -R/-N invocation replaces the full-run record"
        cp "$lt" "$backup"
if [ "$partial" -gt 0 ]; then
    n=$(cd "$d" && ctest -N 2>/dev/null | sed -n 's/^Total Tests: //p' | tail -1)
        echo "RESULT: PASS (--warn-partial: $partial tree(s) have a partial last record and must be re-run in full)"
    # backed up -- a second `ctest -N` later would clobber it again.
    reg_names=$(cd "$d" && ctest -N 2>/dev/null | sed -n 's/^ *Test *#[0-9][0-9]*: //p' | sort -u)
    echo "RESULT: FAIL -- $partial tree(s) have a partial last record; a later ctest -R/-N invocation replaces the full-run record"
        cp "$backup" "$lt"
        rm -f "$backup"
echo "RESULT: PASS -- every configured tree has been executed in full"
    [ -n "$n" ] || n=0

    if [ "$n" -eq 0 ]; then
        printf 'NOTESTS  %-34s (0 tests registered)\n' "$name" >> "$LOG"
        continue
    fi

    checked=$((checked + 1))
    if [ ! -f "$lt" ]; then
        printf 'GAP      %-34s tests=%-4s no LastTest.log\n' "$name" "$n" >> "$LOG"
        gaps=$((gaps + 1))
        continue
    fi
    # LastTest.log records each case as "N/M Test: <name> ..." (the console shows
    # "Test #N:", the log does not -- matching the wrong shape silently counts 0).
    recorded=$(grep -cE '^[0-9]+/[0-9]+ Test: ' "$lt" 2>/dev/null || true)
    # A suite may deliberately exclude tests (qemu-cross-suite.sh excludes
    # pq_slhdsa: SLH-DSA signing is ~1e9 cycles and cannot finish under
    # qemu-user).  The suite writes the excluded names next to the log, so a
    # record that covers "registered minus documented exclusions" is a COMPLETE
    # run of what that suite is supposed to execute -- not a partial one.
    #
    # The expected count is derived from the record itself: every registered
    # name that the record did NOT cover must appear in the exclusion list,
    # otherwise the shortfall is a genuine partial run.
    excluded_names=""
    shortfall=""
