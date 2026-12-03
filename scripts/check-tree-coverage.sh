#!/usr/bin/env bash
#
# Check that every configured build tree has actually been executed.
#
# A tree that was configured but never run (or whose last run recorded zero
# tests) is a coverage gap: it silently contributes nothing to any "everything
# passes" claim.  This gate turns that gap into a non-zero exit.
#
# A partial run is a gap too, and not only a short one.  A tree configured after
# the sources changed registers tests whose executables were never rebuilt, so
# ctest reports them "Not Run" while still writing a LastTest.log with a few
# records from whatever ran before -- recorded>0 alone cannot tell that apart
# from a complete run (round 549: 9 such tests in build/wsl-release-native were
# called OK for several rounds).  So the gate compares the SET of recorded test
# names against the set of registered names, not just the counts.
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
    # one partially run (a subset of the registered tests recorded -- the round
    # 549 blind spot), one bench-only (no tests registered -> not a gap).  Names
    # must match the gate's "build-*" glob, otherwise the fixture is never
    # checked and the selftest would pass vacuously (round 461: all four
    # fixtures were named without the prefix, so every check above was a no-op).
    FIX="${WORK}/tree-coverage-fixture"
    rm -rf "$FIX"
    mkdir -p "$FIX"

    mk() { # mk <name> <mode: good|none|empty|partial|notests>
        d="$FIX/build-$1"
        mkdir -p "$d/Testing/Temporary"
        printf 'CMAKE_HOME_DIRECTORY:INTERNAL=%s\n' "$ROOT" > "$d/CMakeCache.txt"
        case "$2" in
            good)
                printf '1/1 Test: foo ... Passed\n' > "$d/Testing/Temporary/LastTest.log"
                printf 'subdirs("tests")\nadd_test(foo true)\n' > "$d/CTestTestfile.cmake" ;;
            partial)
                printf '1/2 Test: foo ... Passed\n' > "$d/Testing/Temporary/LastTest.log"
                printf 'subdirs("tests")\nadd_test(foo true)\nadd_test(bar true)\n' > "$d/CTestTestfile.cmake" ;;
            empty)
                : > "$d/Testing/Temporary/LastTest.log"
                printf 'subdirs("tests")\nadd_test(foo true)\nadd_test(bar true)\nadd_test(baz true)\n' > "$d/CTestTestfile.cmake" ;;
            none)
                printf 'subdirs("tests")\nadd_test(foo true)\nadd_test(bar true)\n' > "$d/CTestTestfile.cmake" ;;
            notests)
                : > "$d/CTestTestfile.cmake"
                printf 'AEAD_BUILD_TESTS:BOOL=OFF\n' >> "$d/CMakeCache.txt" ;;
        esac
        # The fixture needs its own tests/ subdir, otherwise ctest walks up to
        # the parent tree, finds a stale/empty LastTest.log there and overwrites
        # the fixture log with a zero-record shell (round 461: that made the
        # "healthy" fixture report 0 records).
        mkdir -p "$d/tests"
        # Round 567: a real CMake-generated tree writes one
        # set_tests_properties(... TIMEOUT ...) per add_test (verified: every
        # add_test in build/wsl-gcc has a TIMEOUT property).  A fixture without
        # it is structurally unlike any real tree, so the freshness criterion
        # would treat it as an extraction failure.
        case "$2" in
            good) printf 'set_tests_properties(foo PROPERTIES TIMEOUT "999")\n' > "$d/CTestTestfile.timeout" ;;
            partial) printf 'set_tests_properties(foo PROPERTIES TIMEOUT "999")\nset_tests_properties(bar PROPERTIES TIMEOUT "300")\n' > "$d/CTestTestfile.timeout" ;;
            empty) printf 'set_tests_properties(foo PROPERTIES TIMEOUT "999")\nset_tests_properties(bar PROPERTIES TIMEOUT "300")\nset_tests_properties(baz PROPERTIES TIMEOUT "300")\n' > "$d/CTestTestfile.timeout" ;;
            none) printf 'set_tests_properties(foo PROPERTIES TIMEOUT "999")\nset_tests_properties(bar PROPERTIES TIMEOUT "300")\n' > "$d/CTestTestfile.timeout" ;;
            notests) : > "$d/CTestTestfile.timeout" ;;
        esac
        cat "$d/CTestTestfile.timeout" >> "$d/CTestTestfile.cmake"
        rm -f "$d/CTestTestfile.timeout"
        # Registration freshness (round 558): every test registration lives in a
        # CTestTestfile.cmake that CMake regenerates only when it reconfigures.
        # A tree configured before tests/*/CMakeLists.txt last changed still
        # carries the older metadata -- round 558: 26 trees registered
        # pq_slhdsa at 1800 s and pubkey at 900 s while the sources said 5400 s
        # and 1200 s, and the gate stayed green because it reads only the
        # recorded-run evidence.  The fixture needs a source tree older than its
        # registration, otherwise the freshness check cannot tell a real
        # reconfiguration from a fixture that never had one.
        mkdir -p "$FIX/tests/pq"
        printf '# fixture registration source\n' > "$FIX/tests/CMakeLists.txt"
        printf 'set(AEAD_TEST_TIMEOUT_SECONDS 5400)\n' > "$FIX/tests/pq/CMakeLists.txt"
        touch -d '2020-01-01' "$FIX/tests/CMakeLists.txt" "$FIX/tests/pq/CMakeLists.txt"
    }

    mk healthy good
    mk neverrun none
    mk emptylog empty
    mk partialrun partial
    mk benchonly notests

    # Wiped-log tree (round 551): the tree demonstrably ran the whole set --
    # CTestCostData keeps one line per test ctest actually executed -- but
    # LastTest.log is a 121-byte shell because some `ctest` invocation (a -N
    # count, a wrapper) rewrote it.  The union covers the registered set, so the
    # tree is OK, but the evidence is MERGED (the log alone proves nothing).
    d="$FIX/build-erased"
    mkdir -p "$d/Testing/Temporary" "$d/tests"
    printf 'CMAKE_HOME_DIRECTORY:INTERNAL=%s\n' "$ROOT" > "$d/CMakeCache.txt"
    printf 'subdirs("tests")\nadd_test(foo true)\nadd_test(bar true)\n' > "$d/CTestTestfile.cmake"
    printf 'set_tests_properties(foo PROPERTIES TIMEOUT "999")\nset_tests_properties(bar PROPERTIES TIMEOUT "300")\n' >> "$d/CTestTestfile.cmake"
    printf 'Start testing: Nov 20 16:39 CST\n---\nEnd testing: Nov 20 16:39 CST\n' \
        > "$d/Testing/Temporary/LastTest.log"
    printf 'foo 1 0.01\nbar 1 0.01\n' > "$d/Testing/Temporary/CTestCostData.txt"

    # Partial-evidence tree (round 551): the log was wiped too, but CostData
    # covers only ONE of the two registered tests -- so the union misses one
    # registered test and the tree must stay a gap.  Without this fixture a
    # CostData witness of any size would be mistaken for proof of a complete run.
    d="$FIX/build-partialcost"
    mkdir -p "$d/Testing/Temporary" "$d/tests"
    printf 'CMAKE_HOME_DIRECTORY:INTERNAL=%s\n' "$ROOT" > "$d/CMakeCache.txt"
    printf 'subdirs("tests")\nadd_test(foo true)\nadd_test(bar true)\n' > "$d/CTestTestfile.cmake"
    printf 'set_tests_properties(foo PROPERTIES TIMEOUT "999")\nset_tests_properties(bar PROPERTIES TIMEOUT "300")\n' >> "$d/CTestTestfile.cmake"
    printf 'Start testing: Nov 20 16:39 CST\n---\nEnd testing: Nov 20 16:39 CST\n' \
        > "$d/Testing/Temporary/LastTest.log"
    printf 'foo 1 0.01\n' > "$d/Testing/Temporary/CTestCostData.txt"

    # Merged-evidence tree (round 551 root cause): a `ctest -R ^one$` re-run
    # rewrote LastTest.log so it records only one of two registered tests, while
    # CostData still covers both from the earlier full run.  The union covers the
    # registered set, so the tree is OK, but the log alone must not be read as a
    # complete run -- the status must say MERGED, not FULL.
    d="$FIX/build-merged"
    mkdir -p "$d/Testing/Temporary" "$d/tests"
    printf 'CMAKE_HOME_DIRECTORY:INTERNAL=%s\n' "$ROOT" > "$d/CMakeCache.txt"
    printf 'subdirs("tests")\nadd_test(foo true)\nadd_test(bar true)\n' > "$d/CTestTestfile.cmake"
    printf 'set_tests_properties(foo PROPERTIES TIMEOUT "999")\nset_tests_properties(bar PROPERTIES TIMEOUT "300")\n' >> "$d/CTestTestfile.cmake"
    printf '1/2 Test: foo ... Passed\n' > "$d/Testing/Temporary/LastTest.log"
    printf 'foo 1 0.01\nbar 1 0.01\n' > "$d/Testing/Temporary/CTestCostData.txt"

    # Count-zero tree (round 551): ctest writes "<name> 0 0" for a test it
    # started but never completed (a timeout).  The name is present in
    # CTestCostData but the run_count is 0, so it must NOT count as a witness:
    # a tree that only ever timed out this test is a gap, not OK.
    d="$FIX/build-countzero"
    mkdir -p "$d/Testing/Temporary" "$d/tests"
    printf 'CMAKE_HOME_DIRECTORY:INTERNAL=%s\n' "$ROOT" > "$d/CMakeCache.txt"
    printf 'subdirs("tests")\nadd_test(foo true)\nadd_test(bar true)\n' > "$d/CTestTestfile.cmake"
    printf 'set_tests_properties(foo PROPERTIES TIMEOUT "999")\nset_tests_properties(bar PROPERTIES TIMEOUT "300")\n' >> "$d/CTestTestfile.cmake"
    printf '1/2 Test: foo ... Passed\n' > "$d/Testing/Temporary/LastTest.log"
    printf 'foo 3 0.01\nbar 0 0\n' > "$d/Testing/Temporary/CTestCostData.txt"

    # Failed-test tree (round 551): the log records both tests but one is
    # "Failed".  A recorded test is not a passed test -- a tree that last ran a
    # failing test is a gap, not OK, even though the name set is complete.
    d="$FIX/build-failed"
    mkdir -p "$d/Testing/Temporary" "$d/tests"
    printf 'CMAKE_HOME_DIRECTORY:INTERNAL=%s\n' "$ROOT" > "$d/CMakeCache.txt"
    printf 'subdirs("tests")\nadd_test(foo true)\nadd_test(bar true)\n' > "$d/CTestTestfile.cmake"
    printf 'set_tests_properties(foo PROPERTIES TIMEOUT "999")\nset_tests_properties(bar PROPERTIES TIMEOUT "300")\n' >> "$d/CTestTestfile.cmake"
    printf '1/2 Test: foo\nTest Passed.\n2/2 Test: bar\nTest Failed.\n' > "$d/Testing/Temporary/LastTest.log"

    # A tree under build/<name>/ (no "wsl-" prefix) must be checked too: the
    # cross-architecture checks and per-round scratch builds live there, and a
    # gate that only globs build-* / build/wsl-* silently ignores all of them
    # (round 550).  This fixture is healthy, so a narrow glob still passes the
    # selftest; the assertion below is what makes the glob load-bearing.
    mkdir -p "$FIX/build/fixtreenested/Testing/Temporary" "$FIX/build/fixtreenested/tests"
    printf 'CMAKE_HOME_DIRECTORY:INTERNAL=%s\n' "$ROOT" > "$FIX/build/fixtreenested/CMakeCache.txt"
    printf 'subdirs("tests")\nadd_test(foo true)\n' > "$FIX/build/fixtreenested/CTestTestfile.cmake"
    printf 'set_tests_properties(foo PROPERTIES TIMEOUT "999")\n' >> "$FIX/build/fixtreenested/CTestTestfile.cmake"
    printf '1/1 Test: foo ... Passed\n' > "$FIX/build/fixtreenested/Testing/Temporary/LastTest.log"

    # Stale tree: its libaead.a is older than a source it compiles, so its
    # LastTest.log is evidence about an older revision.  The log itself is
    # complete, so only the staleness check can catch it (round 550).
    d="$FIX/build-stalelib"
    mkdir -p "$d/Testing/Temporary" "$d/tests" "$d/CMakeFiles/aead.dir" "$FIX/src"
    printf 'CMAKE_HOME_DIRECTORY:INTERNAL=%s\n' "$ROOT" > "$d/CMakeCache.txt"
    printf 'subdirs("tests")\nadd_test(foo true)\n' > "$d/CTestTestfile.cmake"
    printf 'set_tests_properties(foo PROPERTIES TIMEOUT "999")\n' >> "$d/CTestTestfile.cmake"
    printf '1/1 Test: foo ... Passed\n' > "$d/Testing/Temporary/LastTest.log"
    printf 'int aead_fixture;\n' > "$d/libaead.a"
    printf '# fixture source the tree compiles\n' > "$FIX/src/fixture.c"
    # build.make is the authority for "which sources this tree compiles"; the
    # lib is older than that source.
    printf '%s\n' "${FIX}/src/fixture.c" > "$d/CMakeFiles/aead.dir/build.make"
    touch -d '2020-01-01' "$d/libaead.a"

    # Registration-freshness control (round 558): the fixture's "source" is a
    # real CMakeLists tree in the fixture root, so the gate's own probe reads it
    # and computes the values every fixture tree must register.  This tree
    # deliberately registers a DIFFERENT value and must be a gap, proving the
    # freshness check is not vacuous (a check that cannot go red is not a check).
    # build-stalereg is a PAIR of trees sharing one fixture source, so the
    # selftest can show the comparison is what fires rather than the fixture:
    #   build-stalereg      registers foo at 999, source says 999  -> OK
    #   build-stalereg-bad  registers foo at 300, source says 999  -> GAP
    # A single tree cannot separate "compares correctly" from "compares the
    # wrong way" (round 558 M1: inverting the comparison left the selftest
    # green because the fixture was inverted with it).  bar=300 in both files
    # is the second registration, which is what makes "inspect every file"
    # load-bearing.
    d="$FIX/build-stalereg"
    mkdir -p "$d/Testing/Temporary" "$d/tests/pq" "$d/tests/aead"
    printf 'CMAKE_HOME_DIRECTORY:INTERNAL=%s\n' "$ROOT" > "$d/CMakeCache.txt"
    printf 'subdirs("tests")\nadd_test(foo true)\nadd_test(bar true)\n' > "$d/CTestTestfile.cmake"
    printf 'set_tests_properties(foo PROPERTIES TIMEOUT "999")\n' \
        > "$d/tests/pq/CTestTestfile.cmake"
    printf 'set_tests_properties(bar PROPERTIES TIMEOUT "300")\n' \
        > "$d/tests/aead/CTestTestfile.cmake"
    printf '1/2 Test: foo ... Passed\n2/2 Test: bar ... Passed\n' \
        > "$d/Testing/Temporary/LastTest.log"
    d="$FIX/build-stalereg-bad"
    mkdir -p "$d/Testing/Temporary" "$d/tests/pq" "$d/tests/aead"
    printf 'CMAKE_HOME_DIRECTORY:INTERNAL=%s\n' "$ROOT" > "$d/CMakeCache.txt"
    printf 'subdirs("tests")\nadd_test(foo true)\nadd_test(bar true)\n' > "$d/CTestTestfile.cmake"
    printf 'set_tests_properties(foo PROPERTIES TIMEOUT "300")\n' \
        > "$d/tests/pq/CTestTestfile.cmake"
    printf 'set_tests_properties(bar PROPERTIES TIMEOUT "300")\n' \
        > "$d/tests/aead/CTestTestfile.cmake"
    printf '1/2 Test: foo ... Passed\n2/2 Test: bar ... Passed\n' \
        > "$d/Testing/Temporary/LastTest.log"
    printf 'set(AEAD_TEST_TIMEOUT_SECONDS 999)\naead_add_test(foo foo.c)\nunset(AEAD_TEST_TIMEOUT_SECONDS)\n' \
        > "$FIX/tests/pq/CMakeLists.txt"
    mkdir -p "$FIX/tests/aead"
    printf 'set(AEAD_TEST_TIMEOUT_SECONDS 300)\naead_add_test(bar bar.c)\nunset(AEAD_TEST_TIMEOUT_SECONDS)\n' \
        > "$FIX/tests/aead/CMakeLists.txt"

    # Missing-log tree (round 559): the tree demonstrably ran the whole set
    # (CostData covers every registered name) but LastTest.log is absent, so the
    # current build's evidence is incomplete.  This is the only GAP branch with
    # no fixture: every other branch is proven red by a named tree, while this
    # one could be deleted from the gate and the selftest would stay green.
    d="$FIX/build-nologfull"
    mkdir -p "$d/Testing/Temporary" "$d/tests"
    printf 'CMAKE_HOME_DIRECTORY:INTERNAL=%s\n' "$ROOT" > "$d/CMakeCache.txt"
    printf 'subdirs("tests")\nadd_test(foo true)\nadd_test(bar true)\n' > "$d/CTestTestfile.cmake"
    printf 'set_tests_properties(foo PROPERTIES TIMEOUT "999")\nset_tests_properties(bar PROPERTIES TIMEOUT "300")\n' >> "$d/CTestTestfile.cmake"
    printf 'foo 1 0.01\nbar 1 0.01\n' > "$d/Testing/Temporary/CTestCostData.txt"

    # No-log tree whose CostData covers only PART of the registered set (round
    # 561): the :484 "CostData covers all" branch must NOT fire here, because
    # cost_missing > 0.  Without this fixture the partial case was only reached
    # through trees that also have a log, so the branch selection itself had no
    # dedicated witness.
    d="$FIX/build-nologpart"
    mkdir -p "$d/Testing/Temporary" "$d/tests"
    printf 'CMAKE_HOME_DIRECTORY:INTERNAL=%s\n' "$ROOT" > "$d/CMakeCache.txt"
    printf 'subdirs("tests")\nadd_test(foo true)\nadd_test(bar true)\n' > "$d/CTestTestfile.cmake"
    printf 'set_tests_properties(foo PROPERTIES TIMEOUT "999")\nset_tests_properties(bar PROPERTIES TIMEOUT "300")\n' >> "$d/CTestTestfile.cmake"
    printf 'foo 1 0.01\n' > "$d/Testing/Temporary/CTestCostData.txt"

    # Zero-registration tree with tests ENABLED (round 560): an empty
    # CTestTestfile.cmake whose CMakeCache does NOT say AEAD_BUILD_TESTS=OFF
    # means the tree was never generated -- that is the :458 GAP branch, and
    # until round 560 it had no fixture (the branch could be deleted and the
    # selftest stayed green, proven by mutating it to NOTESTS).  benchonly is
    # the paired control: same empty registration, but tests disabled -> NOTESTS.
    d="$FIX/build-zeroreg"
    mkdir -p "$d/Testing/Temporary" "$d/tests"
    printf 'CMAKE_HOME_DIRECTORY:INTERNAL=%s\n' "$ROOT" > "$d/CMakeCache.txt"
    : > "$d/CTestTestfile.cmake"

    # False-OK control: a tree whose LastTest.log records MORE tests than are
    # registered.  The count-only predicate (recorded>0) and the set predicate
    # both accept it, but it must still be a gap: the log does not describe a
    # run of this tree's test set, so it is not evidence for it (round 549:
    # a stale log from an older, larger test list was being read as OK).
    d="$FIX/build-stalelog"
    mkdir -p "$d/Testing/Temporary" "$d/tests"
    printf 'CMAKE_HOME_DIRECTORY:INTERNAL=%s\n' "$ROOT" > "$d/CMakeCache.txt"
    printf 'subdirs("tests")\nadd_test(foo true)\n' > "$d/CTestTestfile.cmake"
    printf 'set_tests_properties(foo PROPERTIES TIMEOUT "999")\n' >> "$d/CTestTestfile.cmake"
    printf '1/3 Test: foo ... Passed\n2/3 Test: ghost_a ... Passed\n3/3 Test: ghost_b ... Passed\n' \
        > "$d/Testing/Temporary/LastTest.log"

    # Extraction-failure tree (round 567): the tree registers a test but its
    # CTestTestfile files carry no TIMEOUT property at all, so the freshness
    # extraction yields no registration lines.  An empty extraction used to be
    # read as "no disagreement" and the tree passed silently (D-566); it must be
    # reported as a gap.  The paired build-noextract-ok tree registers the same
    # test with the source value, so the discriminator is the extraction, not the
    # fixture name.
    d="$FIX/build-noextract"
    mkdir -p "$d/Testing/Temporary" "$d/tests"
    printf 'CMAKE_HOME_DIRECTORY:INTERNAL=%s\n' "$ROOT" > "$d/CMakeCache.txt"
    printf 'subdirs("tests")\nadd_test(foo true)\n' > "$d/CTestTestfile.cmake"
    printf '1/1 Test: foo ... Passed\n' > "$d/Testing/Temporary/LastTest.log"
    d="$FIX/build-noextract-ok"
    mkdir -p "$d/Testing/Temporary" "$d/tests"
    printf 'CMAKE_HOME_DIRECTORY:INTERNAL=%s\n' "$ROOT" > "$d/CMakeCache.txt"
    printf 'subdirs("tests")\nadd_test(foo true)\n' > "$d/CTestTestfile.cmake"
    printf 'set_tests_properties(foo PROPERTIES TIMEOUT "999")\n' > "$d/tests/CTestTestfile.cmake"
    printf '1/1 Test: foo ... Passed\n' > "$d/Testing/Temporary/LastTest.log"

    # ctest -N (which the gate runs to count registered tests) rewrites
    # Testing/Temporary/LastTest.log with a zero-record shell, so the fixture
    # log is restored by a ctest wrapper right after the count and before the
    # gate reads the log (round 461: without this the "healthy" fixture log was
    # replaced by an empty shell and the selftest could not tell a real run
    # from an empty log -- it passed vacuously).
    restore_logs() {
        printf '1/1 Test: foo ... Passed\n' > "$FIX/build-healthy/Testing/Temporary/LastTest.log"
        printf '1/2 Test: foo ... Passed\n' > "$FIX/build-partialrun/Testing/Temporary/LastTest.log"
        printf '1/3 Test: foo ... Passed\n2/3 Test: ghost_a ... Passed\n3/3 Test: ghost_b ... Passed\n' \
            > "$FIX/build-stalelog/Testing/Temporary/LastTest.log"
        printf '1/1 Test: foo ... Passed\n' > "$FIX/build-stalelib/Testing/Temporary/LastTest.log"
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
    sout=""
    space_root_probed=0
    [ "$rc" -eq 1 ] || { echo "SELFTEST FAIL: expected rc=1, got $rc"; fail=1; }
    echo "$out" | grep -q 'neverrun' || { echo "SELFTEST FAIL: neverrun not reported"; fail=1; }
    echo "$out" | grep -q 'emptylog' || { echo "SELFTEST FAIL: emptylog not reported"; fail=1; }
    echo "$out" | grep -q 'GAP.*partialrun' || { echo "SELFTEST FAIL: partialrun not reported as a gap"; fail=1; }
    echo "$out" | grep -q 'GAP.*stalelog' || { echo "SELFTEST FAIL: stalelog not reported as a gap"; fail=1; }
    echo "$out" | grep -q 'GAP.*stalelib' || { echo "SELFTEST FAIL: stalelib not reported as a gap"; fail=1; }
    echo "$out" | grep -q 'GAP.*healthy' && { echo "SELFTEST FAIL: healthy reported as a gap"; fail=1; }
    echo "$out" | grep -qE '(GAP|OK).*benchonly' && { echo "SELFTEST FAIL: bench-only reported as a gap"; fail=1; }
    echo "$out" | grep -q 'OK.*healthy' || { echo "SELFTEST FAIL: healthy not reported OK"; fail=1; }
    echo "$out" | grep -q 'NOTESTS.*benchonly' || { echo "SELFTEST FAIL: bench-only not reported NOTESTS"; fail=1; }
    echo "$out" | grep -q 'OK.*fixtreenested' || { echo "SELFTEST FAIL: build/<name> tree not checked"; fail=1; }
    echo "$out" | grep -q 'OK.*erased' || { echo "SELFTEST FAIL: wiped-log tree not reported OK"; fail=1; }
    echo "$out" | grep -q 'OK.*erased.*evidence=MERGED' || { echo "SELFTEST FAIL: wiped-log tree must be MERGED, not FULL"; fail=1; }
    echo "$out" | grep -q 'GAP.*erased' && { echo "SELFTEST FAIL: wiped-log tree misreported as GAP"; fail=1; }
    echo "$out" | grep -q 'GAP.*partialcost' || { echo "SELFTEST FAIL: partial-cost tree not reported GAP"; fail=1; }
    echo "$out" | grep -q 'OK.*merged' || { echo "SELFTEST FAIL: merged-evidence tree not reported OK"; fail=1; }
    echo "$out" | grep -q 'OK.*merged.*evidence=MERGED' || { echo "SELFTEST FAIL: merged tree must be labelled MERGED"; fail=1; }
    echo "$out" | grep -q 'GAP.*merged' && { echo "SELFTEST FAIL: merged tree misreported as GAP"; fail=1; }
    echo "$out" | grep -q 'OK.*healthy.*evidence=FULL' || { echo "SELFTEST FAIL: healthy tree must be FULL"; fail=1; }
    echo "$out" | grep -q 'GAP.*countzero' || { echo "SELFTEST FAIL: count-zero tree not reported GAP"; fail=1; }
    echo "$out" | grep -q 'OK.*countzero' && { echo "SELFTEST FAIL: count-zero tree misreported as OK"; fail=1; }
    echo "$out" | grep -q 'GAP.*failed' || { echo "SELFTEST FAIL: failed-test tree not reported GAP"; fail=1; }
    echo "$out" | grep -q 'OK.*build-failed' && { echo "SELFTEST FAIL: failed-test tree misreported as OK"; fail=1; }
    echo "$out" | grep -q 'GAP.*stalereg-bad' || { echo "SELFTEST FAIL: stale-registration tree not reported GAP"; fail=1; }
    echo "$out" | grep -q 'OK.*stalereg-bad' && { echo "SELFTEST FAIL: stale-registration tree misreported as OK"; fail=1; }
    echo "$out" | grep -q 'OK .*build-stalereg ' || { echo "SELFTEST FAIL: matching-registration tree must be OK"; fail=1; }
    echo "$out" | grep -q 'GAP.*build-stalereg ' && { echo "SELFTEST FAIL: matching-registration tree misreported as GAP"; fail=1; }
    echo "$out" | grep -q 'GAP.*noextract ' || { echo "SELFTEST FAIL: extraction-failure tree not reported GAP"; fail=1; }
    echo "$out" | grep -q 'registration extraction unavailable' || { echo "SELFTEST FAIL: extraction-failure GAP must say freshness was not evaluated"; fail=1; }
    echo "$out" | grep -q 'OK.*build-noextract-ok ' || { echo "SELFTEST FAIL: extraction-success control tree must be OK"; fail=1; }
    echo "$out" | grep -q 'GAP.*noextract-ok' && { echo "SELFTEST FAIL: extraction-success control tree misreported as GAP"; fail=1; }
    echo "$out" | grep -q 'GAP.*nologfull' || { echo "SELFTEST FAIL: missing-log-with-full-cost tree not reported GAP"; fail=1; }
    echo "$out" | grep -q 'no LastTest.log, CTestCostData covers all' || { echo "SELFTEST FAIL: missing-log branch must say the CostData was complete"; fail=1; }
    echo "$out" | grep -q 'OK.*nologfull' && { echo "SELFTEST FAIL: missing-log tree misreported as OK"; fail=1; }
    # Round 563: the shared-output assertions above cannot tell which tree
    # produced the "CostData covers all" line (round 560 shadowing).  A minimal
    # root whose ONLY tree is build-nologfull makes the branch assertion
    # load-bearing: rc and the message depend on :484 alone.
    ZF="${WORK}/tree-coverage-nologfull"
    rm -rf "$ZF"; mkdir -p "$ZF"
    cp -a "$FIX/build-nologfull" "$ZF/build-nologfull"
    fout=$(PATH="$SHIM:$PATH" "$ROOT/scripts/check-tree-coverage.sh" --root "$ZF" 2>&1)
    frc=$?
    [ "$frc" -eq 1 ] || { echo "SELFTEST FAIL: no-log-full-cost root must exit 1, got $frc"; fail=1; }
    echo "$fout" | grep -qE '^GAP +build-nologfull .*no LastTest.log, CTestCostData covers all 2 ' \
        || { echo "SELFTEST FAIL: no-log-full-cost root must use the CostData-complete line with ran_cost=2"; fail=1; }
    echo "$fout" | grep -q 'checked, 1 gap(s)' || { echo "SELFTEST FAIL: no-log-full-cost root gap count must be 1"; fail=1; }
    rm -rf "$ZF"
    # Round 568: the source probe's file list must be NUL-delimited.  An
    # unquoted $(find ...) splits a path containing a space into bogus awk file
    # arguments, which empties SRC_TIMEOUTS and makes the round-565 guard report
    # a false GAP ("source TIMEOUT probe unavailable").  A minimal root whose
    # only tree is build-x makes rc and the OK line depend on the probe alone;
    # the shared `out` assertions are shadowed by the other fixtures' gaps.
    ZS="${WORK}/tree-coverage space"
    rm -rf "$ZS"; mkdir -p "$ZS/build-x/Testing/Temporary" "$ZS/build-x/tests" "$ZS/tests/pq"
    printf 'CMAKE_HOME_DIRECTORY:INTERNAL=x\n' > "$ZS/build-x/CMakeCache.txt"
    printf 'set(AEAD_TEST_TIMEOUT_SECONDS 999)\naead_add_test(foo foo.c)\nunset(AEAD_TEST_TIMEOUT_SECONDS)\n' > "$ZS/tests/pq/CMakeLists.txt"
    printf '# root\n' > "$ZS/tests/CMakeLists.txt"
    printf 'subdirs("tests")\nadd_test(foo true)\n' > "$ZS/build-x/CTestTestfile.cmake"
    printf 'set_tests_properties(foo PROPERTIES TIMEOUT "999")\n' >> "$ZS/build-x/CTestTestfile.cmake"
    printf '1/1 Test: foo ... Passed\n' > "$ZS/build-x/Testing/Temporary/LastTest.log"
    sout=$(PATH="$SHIM:$PATH" "$ROOT/scripts/check-tree-coverage.sh" --root "$ZS" 2>&1)
    src=$?
    space_root_probed=1
    [ "$src" -eq 0 ] || { echo "SELFTEST FAIL: space-containing root must exit 0, got $src"; fail=1; }
    echo "$sout" | grep -q 'source TIMEOUT probe unavailable' && { echo "SELFTEST FAIL: space-containing root must not report the probe unavailable"; fail=1; }
    echo "$sout" | grep -qE '^OK +build-x ' || { echo "SELFTEST FAIL: space-containing root must be OK"; fail=1; }
    echo "$sout" | grep -q 'checked, 0 gap(s)' || { echo "SELFTEST FAIL: space-containing root gap count must be 0"; fail=1; }
    rm -rf "$ZS"
    # Round 565: a root with no tests/ declarations yields an empty SRC_TIMEOUTS.
    # The gate must report that as a gap, not silently skip the freshness check.
    ZT="${WORK}/tree-coverage-nosrc"
    rm -rf "$ZT"; mkdir -p "$ZT/build-x/Testing/Temporary" "$ZT/build-x/tests"
    printf 'CMAKE_HOME_DIRECTORY:INTERNAL=x\n' > "$ZT/build-x/CMakeCache.txt"
    printf 'subdirs("tests")\nadd_test(foo true)\n' > "$ZT/build-x/CTestTestfile.cmake"
    printf '1/1 Test: foo ... Passed\n' > "$ZT/build-x/Testing/Temporary/LastTest.log"
    tout=$(PATH="$SHIM:$PATH" "$ROOT/scripts/check-tree-coverage.sh" --root "$ZT" 2>&1)
    trc=$?
    [ "$trc" -eq 1 ] || { echo "SELFTEST FAIL: no-source-timeout root must exit 1, got $trc"; fail=1; }
    echo "$tout" | grep -q 'source TIMEOUT probe unavailable' || { echo "SELFTEST FAIL: empty source probe must be reported, not skipped"; fail=1; }
    echo "$tout" | grep -q 'checked, 1 gap(s)' || { echo "SELFTEST FAIL: no-source-timeout root gap count must be 1"; fail=1; }
    rm -rf "$ZT"
    echo "$out" | grep -q 'GAP.*nologpart' || { echo "SELFTEST FAIL: partial-cost no-log tree not reported GAP"; fail=1; }
    ZP="${WORK}/tree-coverage-nologpart"
    rm -rf "$ZP"; mkdir -p "$ZP"
    cp -a "$FIX/build-nologpart" "$ZP/build-nologpart"
    pout=$(PATH="$SHIM:$PATH" "$ROOT/scripts/check-tree-coverage.sh" --root "$ZP" 2>&1)
    prc=$?
    [ "$prc" -eq 1 ] || { echo "SELFTEST FAIL: partial-cost no-log root must exit 1, got $prc"; fail=1; }
    echo "$pout" | grep -qE '^GAP +build-nologpart .*no LastTest.log$' || { echo "SELFTEST FAIL: partial-cost no-log tree must use the plain no-log GAP line"; fail=1; }
    echo "$pout" | grep -q 'CTestCostData covers all' && { echo "SELFTEST FAIL: partial-cost no-log tree must not claim CostData covers all"; fail=1; }
    rm -rf "$ZP"
    # Round 560: the fixture set as a whole already exits 1, so a bare
    # `grep GAP.*zeroreg` assertion is shadowed by other trees' gaps -- deleting
    # it left the selftest green (N3/N7).  Coverage must come from a minimal
    # root whose ONLY tree is build-zeroreg, where rc and the GAP line depend on
    # the :458 branch alone.
    ZR="${WORK}/tree-coverage-zeroreg"
    rm -rf "$ZR"; mkdir -p "$ZR"
    cp -a "$FIX/build-zeroreg" "$ZR/build-zeroreg"
    zout=$(PATH="$SHIM:$PATH" "$ROOT/scripts/check-tree-coverage.sh" --root "$ZR" 2>&1)
    zrc=$?
    [ "$zrc" -eq 1 ] || { echo "SELFTEST FAIL: zero-registration-only root must exit 1, got $zrc"; fail=1; }
    echo "$zout" | grep -qE '^GAP +build-zeroreg ' || { echo "SELFTEST FAIL: zero-registration-only root must report it GAP"; fail=1; }
    echo "$zout" | grep -q '0 tests registered, tests not disabled' || { echo "SELFTEST FAIL: zero-registration GAP must say tests are not disabled"; fail=1; }
    echo "$zout" | grep -q 'checked, 1 gap(s)' || { echo "SELFTEST FAIL: zero-registration-only root gap count must be 1"; fail=1; }
    rm -rf "$ZR"
    # Paired control: the same empty registration with tests disabled is NOT a
    # gap, so the branch discriminates on the cache flag rather than on emptiness.
    ZC="${WORK}/tree-coverage-zeroreg-off"
    rm -rf "$ZC"; mkdir -p "$ZC"
    cp -a "$FIX/build-benchonly" "$ZC/build-benchonly"
    cout=$(PATH="$SHIM:$PATH" "$ROOT/scripts/check-tree-coverage.sh" --root "$ZC" 2>&1)
    crc=$?
    [ "$crc" -eq 0 ] || { echo "SELFTEST FAIL: tests-disabled-only root must exit 0, got $crc"; fail=1; }
    echo "$cout" | grep -q 'NOTESTS  *build-benchonly' || { echo "SELFTEST FAIL: tests-disabled-only root must report NOTESTS"; fail=1; }
    rm -rf "$ZC"

    # Mutation (round 558): a tree whose registration disagrees with the source
    # must be a gap, and the matching tree must stay OK.  Setting the matching
    # tree's value away from the source must turn it red -- the pair proves the
    # comparison is what fires, not the fixture's age or the tree's name.
    restore_logs
    printf 'set_tests_properties(foo PROPERTIES TIMEOUT "12345")\n' \
        > "$FIX/build-stalereg/tests/pq/CTestTestfile.cmake"
    PATH="$SHIM:$PATH" "$ROOT/scripts/check-tree-coverage.sh" --root "$FIX" >/dev/null 2>&1
    [ $? -eq 1 ] || { echo "SELFTEST FAIL: mutation (registration freshness, broken) still rc!=1"; fail=1; }
    restore_logs
    printf 'set_tests_properties(foo PROPERTIES TIMEOUT "999")\n' \
        > "$FIX/build-stalereg/tests/pq/CTestTestfile.cmake"
    PATH="$SHIM:$PATH" "$ROOT/scripts/check-tree-coverage.sh" --root "$FIX" >/dev/null 2>&1
    [ $? -eq 1 ] || { echo "SELFTEST FAIL: mutation (registration freshness, corrected) still rc!=1"; fail=1; }
    restore_logs

    # Mutation: an empty log is not a run -- removing the "recorded" test from a
    # healthy tree must make it a gap.  restore_logs first so the mutation is
    # the only difference from the healthy state.
    restore_logs
    : > "$FIX/build-healthy/Testing/Temporary/LastTest.log"
    PATH="$SHIM:$PATH" "$ROOT/scripts/check-tree-coverage.sh" --root "$FIX" >/dev/null 2>&1
    [ $? -eq 1 ] || { echo "SELFTEST FAIL: mutation (valid log) still rc!=1"; fail=1; }
    restore_logs

    # Mutation: a partial run is a gap even though it records tests.  Deleting a
    # registered test's record must turn the healthy tree into a gap (round 549:
    # recorded>0 alone called such trees OK).  Give the healthy fixture two
    # registered tests and record only one, so the count comparison is not what
    # fires -- the missing name is.
    restore_logs
    printf 'subdirs("tests")\nadd_test(foo true)\nadd_test(bar true)\n' \
        > "$FIX/build-healthy/CTestTestfile.cmake"
    PATH="$SHIM:$PATH" "$ROOT/scripts/check-tree-coverage.sh" --root "$FIX" >/dev/null 2>&1
    [ $? -eq 1 ] || { echo "SELFTEST FAIL: mutation (partial run) still rc!=1"; fail=1; }
    restore_logs
    printf 'subdirs("tests")\nadd_test(foo true)\n' \
        > "$FIX/build-healthy/CTestTestfile.cmake"

    SELFTEST_BANNER="never-run, empty-log, partial and stale-registration trees are gaps, bench-only is not, space-containing roots probed"
    # Round 571: the banner must be backed by the witness it names, not by a
    # literal string -- otherwise deleting the space-root fixture left the
    # assertion green (M1).  $sout is that fixture's own gate output.
    # Round 572: these assertions must run BEFORE the `fail` check below --
    # placed after it, they set fail=1 and the script still printed PASS.
    [ "$space_root_probed" -eq 1 ] || { echo "SELFTEST FAIL: banner names a space-root witness that never ran"; fail=1; }
    case "$sout" in
        *"build-x"*) ;;
        *) echo "SELFTEST FAIL: banner names a space-root witness that produced no output"; fail=1 ;;
    esac
    if [ "$fail" -ne 0 ]; then
        echo "SELFTEST: FAIL"
        exit 1
    fi
    echo "SELFTEST: PASS -- $SELFTEST_BANNER"
    exit 0
fi

LOG="${ROOT}/build/tree-coverage.log"
mkdir -p "${ROOT}/build"
: > "$LOG"

gaps=0
checked=0

# Source-of-truth timeouts, derived once by the same interpreter that writes
# CTestTestfile.cmake (round 558).  The gate must not parse CMake itself, and
# hand-copying the values here would be a second source that can drift.  The
# probe configures a throwaway tree in WORK and reads the generated
# CTestTestfile files, so what is compared is CMake's own output for the current
# sources, not a transcription of them.  Empty when CMake is unavailable or the
# probe fails, in which case the freshness check is skipped rather than guessed.
SRC_TIMEOUTS=""
if [ -f "${ROOT}/tests/CMakeLists.txt" ]; then
    # Only the budgets a source file DECLARES explicitly.  Enumerating every
    # aead_add_test() and assuming the 300 s default is wrong twice over: the
    # default is a fallback in the macro, not a per-test declaration, and
    # several directories register tests through foreach() with a computed
    # name (block_tiers_${_tier}, backend_reachability_env_${_env_case}) or
    # only under a condition (arm/*, aead_diff, digest_*_openssl), so a static
    # read cannot reproduce the tree's set (round 558: 17 trees were flagged for
    # name and default differences that were artefacts of the enumeration, not
    # of stale registration).  The gate therefore asks: for each test whose
    # budget the source sets in black and white, does the tree register the same
    # number?  A tree that missed a reconfiguration still disagrees on exactly
    # those (pq_slhdsa 1800 vs 5400, pubkey 900 vs 1200).
    # Round 568: the file list must be NUL-delimited.  An unquoted $(find ...)
    # splits on whitespace, so a root whose path contains a space produced bogus
    # awk file arguments ("fatal: cannot open file `/tmp/aead'") and an empty
    # SRC_TIMEOUTS, which the round-565 guard then reported as a false GAP
    # ("source TIMEOUT probe unavailable").  -print0 + mapfile -d '' keeps every
    # path intact, matching how the tree-side extraction below is written.
    mapfile -d '' _src_cmake < <(find "${ROOT}/tests" -name CMakeLists.txt -print0 | sort -z)
    SRC_TIMEOUTS=$(awk '
        FNR==1 { pending="" }
        /set\(AEAD_TEST_TIMEOUT_SECONDS[[:space:]]+[0-9]+/ {
            v=$0; sub(/.*AEAD_TEST_TIMEOUT_SECONDS[[:space:]]+/,"",v); sub(/[^0-9].*/,"",v)
            pending=v
        }
        /^[[:space:]]*aead_add_test\(/ {
            n=$0; sub(/.*aead_add_test\(/,"",n); sub(/[[:space:]].*/,"",n)
            if (pending != "") { print n "=" pending; pending="" }
        }
        /set_tests_properties\(/ {
            n=$0; sub(/.*set_tests_properties\(/,"",n); sub(/[[:space:]].*/,"",n)
            v=$0; sub(/.*TIMEOUT[[:space:]]+/,"",v); sub(/[^0-9].*/,"",v)
            if (n != "" && v != "") print n "=" v
        }
        /unset\(AEAD_TEST_TIMEOUT_SECONDS\)/ { pending="" }
    ' "${_src_cmake[@]}" | sort -u)
fi

# Every configured tree the project can have: build-<name> and build/<name>.
# The glob is deliberately not limited to "wsl-*": trees such as the cross
# architecture checks (build/arm32-check, build/riscv64-check, ...) and the
# per-round scratch builds are configured, built and executed exactly like the
# wsl-* ones, and a tree the gate cannot see is a tree whose evidence nobody
# audits (round 550: fifteen such trees existed, ten with a libaead.a older than
    # the sources).  Round 577: there is no tree registry in this gate -- the
    # glob is the registry, and a directory must also contain CMakeCache.txt to
    # be treated as a tree.  A path outside the glob, and a glob member without
    # a cache (build/msvc-x64, build/tests), are not audited at all; a cached
    # tree inside the glob is judged by its own evidence, never by its name, so
    # an unregistered tree is reported as GAP or OK, not as UNREGISTERED.
for d in "${ROOT}"/build-*/ "${ROOT}"/build/*/; do
    [ -d "$d" ] || continue
    [ -f "$d/CMakeCache.txt" ] || continue
    case "$d" in
        */verify-isa-flags|*/perf-floor-gate) continue ;;    esac

    name=$(basename "$d")
    # Collect registered test names from the CTestTestfile tree instead of
    # running `ctest -N`: ctest rewrites Testing/Temporary/LastTest.log on every
    # invocation (including -N), which would erase the very evidence this gate
    # reads (round 461).  add_test() entries are the authority for "registered".
    reg_tmp="${WORK}/w550_reg.$$"
    # Round 551: the anchor must not match `set_tests_properties(<name> ...)` --
    # requiring the `(` immediately after the identifier keeps the extraction to
    # real add_test() calls (a `set_tests_properties(aead_any` line was being
    # counted as a registered test named `set_tests_properties(aead_any`).
    find "$d" -name CTestTestfile.cmake -print0 2>/dev/null \
        | xargs -0 cat 2>/dev/null \
        | awk '/^[[:space:]]*add_test[[:space:]]*\(/{n=$0;
                sub(/.*add_test[[:space:]]*\(/,"",n); sub(/[[:space:]].*/,"",n);
                gsub(/"/,"",n); print n}' | sort -u > "$reg_tmp"
    n=$(wc -l < "$reg_tmp")
    [ -n "$n" ] || n=0

    if [ "$n" -eq 0 ]; then
        rm -f "$reg_tmp"
        # A tree with no tests is only exempt when it is a registered
        # AEAD_BUILD_TESTS=OFF tree; otherwise "no tests" means the tree was
        # never generated, which is itself a gap.
        if [ -f "$d/CMakeCache.txt" ] && \
           grep -q '^AEAD_BUILD_TESTS:BOOL=OFF' "$d/CMakeCache.txt" 2>/dev/null; then
            printf 'NOTESTS  %-34s (0 tests registered)\n' "$name" >> "$LOG"
        else
            printf 'GAP      %-34s (0 tests registered, tests not disabled)\n' "$name" >> "$LOG"
            gaps=$((gaps + 1))
        fi
        continue
    fi

    checked=$((checked + 1))
    lt="$d/Testing/Temporary/LastTest.log"
    cost="$d/Testing/Temporary/CTestCostData.txt"
    cost_names="${WORK}/w551_cost.$$"
    # A CostData line is "<name> <run_count> <avg_time>".  run_count==0 means
    # ctest recorded the test name but never completed it (a timeout writes the
    # name with count 0); it is not a run witness.  Only count>0 counts.
    if [ -f "$cost" ] && [ -s "$cost" ]; then
        awk 'NF && $2>0 {print $1}' "$cost" | sort -u > "$cost_names"
    else
        : > "$cost_names"
    fi
    ran_cost=$(wc -l < "$cost_names")
    if [ ! -f "$lt" ]; then
        # A missing log with a full CostData witness means ctest ran the whole
        # set and something later removed the log.  That is still a gap: the
        # current build's evidence is incomplete, so re-run the tree.
        # Round 561: the rm used to run BEFORE the comm, so comm read a deleted
        # reg_tmp and failed.  Compute first, remove after.  (bash makes
        # `[ "" -eq 0 ]` FALSE, so the failure mode was a silently wrong
        # branch choice, not a false pass -- hence no extra guard here: the
        # value comes from `wc -l`, which always prints an integer.)
        cost_missing=$(comm -23 "$reg_tmp" "$cost_names" 2>/dev/null | wc -l)
        rm -f "$reg_tmp" "$cost_names"
        if [ "$ran_cost" -gt 0 ] && [ "$cost_missing" -eq 0 ]; then
            printf 'GAP      %-34s tests=%-4s no LastTest.log, CTestCostData covers all %s -- evidence incomplete, re-run this tree\n' \
                "$name" "$n" "$ran_cost" >> "$LOG"
        else
            printf 'GAP      %-34s tests=%-4s no LastTest.log\n' "$name" "$n" >> "$LOG"
        fi
        gaps=$((gaps + 1))
        continue
    fi
    rec_tmp="${WORK}/w550_rec.$$"
    grep -oE '^[0-9]+/[0-9]+ Test: [a-zA-Z0-9_-]+' "$lt" 2>/dev/null \
        | sed -E 's/.*Test: //' | sort -u > "$rec_tmp"
    recorded=$(wc -l < "$rec_tmp")
    # Round 551 (root cause): ctest REWRITES Testing/Temporary/LastTest.log on
    # every invocation -- including `ctest -N` (a read-only count) and any
    # `ctest -R <subset>` re-run.  The log is therefore a snapshot of the LAST
    # call, not a cumulative record.  Reading it as "the tree's run" made a
    # single-test re-run (e.g. `ctest -R ^pq_slhdsa$`) look like a tree that ran
    # one test out of eighty, and made `ctest -N` look like an erased tree.
    # CTestCostData.txt is ctest's own cumulative witness (one line per test it
    # executed, across rounds), so the two together are the honest evidence:
    #   - LastTest.log records the tests the most recent call ran;
    #   - CostData covers every test ctest has ever executed in this tree.
    # A tree is OK when their union covers the registered set; the status line
    # says whether that was one full run (FULL) or a merge of several calls
    # (MERGED).  MERGED is weaker than FULL -- it cannot catch a regression that
    # only appears when tests run together -- so it is labelled, not hidden.
    # A tree whose CostData covers only part of its registered set is a GAP.
    union_tmp="${WORK}/w551_union.$$"
    cat "$rec_tmp" "$cost_names" 2>/dev/null | sort -u > "$union_tmp"
    union_missing=$(comm -23 "$reg_tmp" "$union_tmp" 2>/dev/null | wc -l)
    # CostData is cumulative across rounds, so it may name tests this tree no
    # longer registers (renamed/removed since an older run); those extras are
    # not evidence against the current build and are ignored here.  Extras in
    # LastTest.log ARE a staleness signal and are checked separately below.
    if [ "${recorded:-0}" -eq 0 ] && [ "$ran_cost" -eq 0 ]; then
        rm -f "$reg_tmp" "$rec_tmp" "$cost_names" "$union_tmp"
        printf 'GAP      %-34s tests=%-4s LastTest.log records 0 tests, no CTestCostData witness\n' \
            "$name" "$n" >> "$LOG"
        gaps=$((gaps + 1))
        continue
    fi
    if [ "$union_missing" -ne 0 ]; then
        rm -f "$reg_tmp" "$rec_tmp" "$cost_names" "$union_tmp"
        printf 'GAP      %-34s tests=%-4s recorded=%-4s cost=%-4s %s registered test(s) have no run witness (log or CostData)\n' \
            "$name" "$n" "$recorded" "$ran_cost" "$union_missing" >> "$LOG"
        gaps=$((gaps + 1))
        continue
    fi
    if [ "$recorded" -eq "$n" ]; then
        evidence=FULL
    else
        evidence=MERGED
    fi
    rm -f "$cost_names" "$union_tmp"
    # A log that records a test this tree does not register is stale evidence
    # from another configuration: it cannot witness this tree's run.  (The union
    # check above already failed the tree for a missing name; this catches the
    # extra-name case without hiding it behind "not registered" in the union.)
    extra=$(comm -13 "$reg_tmp" "$rec_tmp" 2>/dev/null | wc -l)
    if [ "$extra" -ne 0 ]; then
        rm -f "$reg_tmp" "$rec_tmp"
        printf 'GAP      %-34s tests=%-4s recorded=%-4s %s recorded test(s) not registered (stale log)\n' \
            "$name" "$n" "$recorded" "$extra" >> "$LOG"
        gaps=$((gaps + 1))
        continue
    fi
    # Round 551: a recorded test is not a passed test.  ctest writes a
    # "<n>/<m> Test: <name>" header for every test it attempted, then a
    # "Test Passed." or "Test Failed." line when it finishes.  A tree whose
    # latest run left a test Failed must not be called OK -- the gate exists to
    # close the "compiled but never verified" face, and a timed-out SLH-DSA is
    # exactly that.
    failed_tmp="${WORK}/w551_failed.$$"
    awk '
        /^[0-9]+\/[0-9]+ Test: / { name=$0; sub(/.*Test: /,"",name); sub(/[[:space:]].*/,"",name) }
        /^Test Failed\./ { if (name != "") { print name; name="" } }
    ' "$lt" 2>/dev/null | sort -u > "$failed_tmp"
    nfailed=$(wc -l < "$failed_tmp")
    if [ "$nfailed" -ne 0 ]; then
        failed_names=$(tr '\n' ' ' < "$failed_tmp")
        rm -f "$reg_tmp" "$rec_tmp" "$failed_tmp"
        printf 'GAP      %-34s tests=%-4s recorded=%-4s %s recorded test(s) failed: %s\n' \
            "$name" "$n" "$recorded" "$nfailed" "$failed_names" >> "$LOG"
        gaps=$((gaps + 1))
        continue
    fi
    rm -f "$failed_tmp" "$reg_tmp" "$rec_tmp"
    # Staleness: a tree whose libaead.a predates a source file it actually
    # compiles was not built from the current sources, so whatever it ran is
    # evidence about an older revision.  Round 549: build/wsl-release-native had
    # a lib two days older than tests/digest/CMakeLists.txt and therefore
    # registered nine tests whose executables did not exist.
    #
    # Only the sources this tree compiles count.  Comparing against every file
    # under src/ is wrong twice over: an x86-64 tree never compiles src/arm/*
    # (round 550: wsl-gcc was flagged because src/arm/sha256_ce.c was newer),
    # and a build with nothing to do does not refresh the archive timestamp
    # (round 538), so a healthy tree can look stale forever.  The object
    # directory is the authority for "which sources this tree compiles".
    stale=0
    lib="$d/libaead.a"
    if [ -f "$lib" ]; then
        # The library's own object directory records which sources it compiled
        # (build.make) -- the authority for "which sources this tree compiles".
        objdir="$d/CMakeFiles/aead.dir"
        libt=$(stat -c %Y "$lib")
        if [ -f "$objdir/build.make" ]; then
            while IFS= read -r p; do
                [ -f "$p" ] || continue
                pt=$(stat -c %Y "$p" 2>/dev/null) || continue
                if [ "$pt" -gt "$libt" ]; then
                    stale=1
                    break
                fi
            done < <(tr ' \t' '\n\n' < "$objdir/build.make" \
                      | grep -E '^/.*\.[ch]$' | sort -u)
        fi
    fi
    if [ "$stale" -ne 0 ]; then
        printf 'GAP      %-34s tests=%-4s recorded=%-4s libaead.a older than sources\n' \
            "$name" "$n" "$recorded" >> "$LOG"
        gaps=$((gaps + 1))
        continue
    fi
    # Witness freshness (round 770): a tree whose binaries were rebuilt after
    # its last test run has evidence for the OLD binaries.  The gate above
    # only asks whether the library is older than the sources, which stays
    # true after a rebuild; it never asks whether the recorded run happened
    # after the rebuild.  Measured on 25 of 27 trees: libaead.a dated 12-03
    # while LastTest.log dated 11-24, and every one still reported OK.  Touch
    # the library one day into the future -- a nine-day gap -- and it still
    # reported OK, so the criterion was absent rather than merely loose.
    #
    # The witness is the newer of the two evidence files: LastTest.log is
    # rewritten by every ctest call and CTestCostData.txt accumulates, so the
    # later of the two is when this tree was last exercised.  Compare against
    # the test executables rather than libaead.a: a tree can rebuild one test
    # (or relink it) without touching the archive, and it is the executables
    # the witness is evidence for.
    witness_stale=0
    if [ -f "$lib" ]; then
        wlt=0
        [ -f "$lt" ] && wlt=$(stat -c %Y "$lt" 2>/dev/null || echo 0)
        wcost=0
        [ -f "$cost" ] && wcost=$(stat -c %Y "$cost" 2>/dev/null || echo 0)
        wit=$wlt
        [ "$wcost" -gt "$wit" ] && wit=$wcost
        newest_bin=0
        while IFS= read -r b; do
            [ -f "$b" ] || continue
            bt=$(stat -c %Y "$b" 2>/dev/null) || continue
            [ "$bt" -gt "$newest_bin" ] && newest_bin=$bt
        done < <(find "$d/tests" -maxdepth 3 -type f -perm -u+x 2>/dev/null)
        if [ "$newest_bin" -gt 0 ] && [ "$wit" -lt "$newest_bin" ]; then
            witness_stale=1
        fi
    fi
    if [ "$witness_stale" -ne 0 ]; then
        printf 'GAP      %-34s tests=%-4s recorded=%-4s test binaries newer than the run witness -- re-run this tree\n' \
            "$name" "$n" "$recorded" >> "$LOG"
        gaps=$((gaps + 1))
        continue
    fi
    # Registration freshness (round 558): a test's TIMEOUT and other properties
    # are frozen into CTestTestfile.cmake at configure time, so a tree configured
    # before tests/*/CMakeLists.txt last changed runs its tests under metadata
    # that no longer matches the sources.  Round 558: 26 of 28 trees still
    # registered pq_slhdsa at 1800 s (source: 5400 s) and pubkey at 900 s
    # (source: 1200 s); one tree ran 1690.65 s against a 1800 s wall, a 6%
    # margin, while the source budget was 5400 s.
    #
    # mtime alone cannot decide this: CMake does NOT rewrite a CTestTestfile
    # whose content is unchanged, so a tree that was reconfigured after the
    # source change keeps the mtime of its last real change (round 558: the
    # wsl-gcc tests/CTestTestfile.cmake stayed at 11-14 while its pq/ and aead/
    # siblings were regenerated at 21:41).  Comparing the whole tree against the
    # newest source therefore flags every tree forever.  The honest test is
    # per-registration: the timeout a tree registers for a test must equal the
    # timeout its own source directory computes.  Recomputing the source value
    # means parsing CMake, which a shell gate should not do; instead the source
    # tree's current value is captured once, at the top of the run, by asking
    # CMake to print it -- the same interpreter that generated the files.
    regfresh=1
    if [ -z "${SRC_TIMEOUTS:-}" ]; then
        # Round 565: an empty SRC_TIMEOUTS means the source probe could not
        # produce the authoritative values (CMake absent, tests/ missing, or the
        # extraction failed).  Skipping the check silently is a false pass -- the
        # gate would report PASS while the registration-freshness criterion was
        # never evaluated.  Fail loudly instead.
        printf 'GAP      %-34s tests=%-4s source TIMEOUT probe unavailable -- registration freshness not evaluated\n' \
            "$name" "$n" >> "$LOG"
        gaps=$((gaps + 1))
        continue
    fi
    if [ -n "${SRC_TIMEOUTS:-}" ]; then
        # SRC_TIMEOUTS is "<name>=<timeout>" lines derived from the source tree
        # (see below).  The tree's own registrations are extracted ONCE per tree:
        # a find|xargs per test is O(tests x registration files), which took the
        # gate from seconds to minutes (round 558: 28 trees x 84 tests).
        reg_all="${WORK}/w558_reg.$$"
        regall_found=0
        # `xargs cat` exits 141 (SIGPIPE) when a registration file list is empty
        # or a reader closes early, and `set -o pipefail` turns that into a
        # failure that silently empties reg_all (round 558: the fixture tree
        # with two registration files was reported OK because its extracted
        # value set was empty).  `|| true` keeps the extraction best-effort;
        # an empty reg_all means "no registrations found", which the loop
        # treats as no evidence and the earlier checks already cover.
        # `find -exec cat` rather than `find | xargs cat`: the pipe makes
        # `xargs cat` exit 141 (SIGPIPE) under `set -o pipefail`, which empties
        # reg_all and silently disables the whole check (round 558: the fixture
        # tree was reported OK while its registration was stale).
        find "$d" -name CTestTestfile.cmake -exec cat {} + 2>/dev/null \
            | awk '
                {
                    name=""
                    if (match($0, /set_tests_properties\([^[:space:]]+/)) {
                        name=substr($0, RSTART+21, RLENGTH-21)
                    }
                    if (name != "" && match($0, /TIMEOUT "[0-9][0-9]*"/)) {
                        v=$0; sub(/.*TIMEOUT "/,"",v); sub(/".*/,"",v)
                        print name "=" v
                    }
                }' | sort -u > "$reg_all" || true
        while IFS='=' read -r tname tval; do
            [ -n "$tname" ] || continue
            reg=$(awk -F= -v k="$tname" '$1==k {print $2; exit}' "$reg_all")
            if [ -n "$reg" ]; then
                regall_found=1
                if [ "$reg" != "$tval" ]; then
                    regfresh=0
                    break
                fi
            fi
        done <<< "$SRC_TIMEOUTS"
        rm -f "$reg_all"
        # Round 567: an empty extraction must not silently pass.  CMake writes one
        # set_tests_properties(... TIMEOUT ...) per add_test, so a tree that
        # registers tests but yields no registration line means the extraction
        # failed, which is a gap.  A tree with no registration at all was already
        # handled above (n==0).
        if [ "$regall_found" -eq 0 ] && [ "$n" -gt 0 ]; then
            printf 'GAP      %-34s tests=%-4s registration extraction unavailable -- freshness not evaluated\n' \
                "$name" "$n" >> "$LOG"
            gaps=$((gaps + 1))
            continue
        fi
    fi
    if [ "$regfresh" -eq 0 ]; then
        printf 'GAP      %-34s tests=%-4s recorded=%-4s registered TIMEOUT differs from tests/ sources (registration not reconfigured)\n' \
            "$name" "$n" "$recorded" >> "$LOG"
        gaps=$((gaps + 1))
        continue
    fi
    printf 'OK       %-34s tests=%-4s recorded=%-4s evidence=%s\n' \
        "$name" "$n" "$recorded" "$evidence" >> "$LOG"
done

cat "$LOG"
printf '\ncheck-tree-coverage: %s test-bearing tree(s) checked, %s gap(s)\n' \
    "$checked" "$gaps"
[ "$gaps" -eq 0 ] || exit 1
echo "RESULT: PASS -- every configured tree has been executed"
