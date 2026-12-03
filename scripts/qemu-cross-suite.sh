#!/usr/bin/env bash
#
# Execute an already-configured cross build's CTest suite under QEMU.
#
# Why this exists
# ---------------
# scripts/build-all.sh cross-builds aarch64 and runs its tests, and
# scripts/build-s390x-endian.sh runs every s390x test binary under qemu-s390x.
# The remaining targets -- riscv64, loongarch64, ppc64le, mips64 -- were only
# ever *built* (scripts/rebuild-known-trees.sh), so their ISA-dispatched
# kernels had never
# been executed anywhere: a wrong word size, a wrong big-endian byte order, a
# broken LSX/MSA/VSX/Zkn path or a mis-gated dispatch could not fail any test.
# This script closes that hole for any tree that already has an emulator wired
# into its CTest commands.
#
# Usage:
#   scripts/qemu-cross-suite.sh [--build-dir DIR] [--exclude REGEX] [--jobs N]
#                               [--log FILE] [--timeout SECONDS] [--selftest]
#                               [--verbose]
#
#   --build-dir  configured cross build (default: build-deliver-riscv64)
#   --exclude    CTest -E pattern (default: pq_slhdsa)
#   --jobs       ctest -j value (default: min(nproc, 8))
#   --log        tee the whole run to this file
#   --timeout    per-test timeout override passed to ctest
#   --selftest   drive the verdict logic with a stub ctest and exit; needs no
#                build (used by the mutation test and by build-all.sh)
#
# Why pq_slhdsa is excluded by default
# ------------------------------------
# An SLH-DSA signature costs ~1e9 cycles, so the full parameter sweep is ~426 s
# natively and does not finish under emulation at all (tests/pq/CMakeLists.txt
# documents this and the s390x gate substitutes test_pq_slhdsa_be, which keeps
# every keyGen vector and drops the expensive signing vectors). Running it here
# would turn the stage into a timeout test that says nothing about portability,
# so it is excluded -- loudly, with the reason above, and only by default: pass
# --exclude '' to run everything.
#
# Exit status:
#   0  every executed test passed
#   1  at least one test failed, or the run produced no tests
#   2  usage error
#   3  build directory missing / not a cross build / emulator declared but absent
#
set -uo pipefail

ROOT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
BUILD_DIR="${ROOT_DIR}/build-deliver-riscv64"
EXCLUDE='pq_slhdsa'
JOBS=''
LOG=''
TIMEOUT=''
SELFTEST=0
VERBOSE=0

usage() {
    sed -n '2,45p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
    exit 2
}

while [ $# -gt 0 ]; do
    case "$1" in
        --build-dir) BUILD_DIR="$2"; shift 2 ;;
        --exclude)   EXCLUDE="$2"; shift 2 ;;
        --jobs)      JOBS="$2"; shift 2 ;;
        --log)       LOG="$2"; shift 2 ;;
        --timeout)   TIMEOUT="$2"; shift 2 ;;
        --selftest)  SELFTEST=1; shift ;;
        --verbose)   VERBOSE=1; shift ;;
        -h|--help)   usage ;;
        *) echo "error: unknown argument '$1'" >&2; usage ;;
    esac
done

# ---------------------------------------------------------------------------
# Verdict logic, extracted so the selftest can drive it with manufactured
# output. Takes the ctest exit status and the captured output.
# ---------------------------------------------------------------------------
verdict() {
    local rc="$1" out="$2" arch="$3" passed total
    total=$(printf '%s\n' "$out" \
        | sed -n 's/.*Total Test time.*//; s/^ *\([0-9][0-9]*\)% tests passed, .* out of \([0-9][0-9]*\).*/\2/p' \
        | tail -1)
    passed=$(printf '%s\n' "$out" \
        | sed -n 's/^ *\([0-9][0-9]*\)% tests passed, .* out of \([0-9][0-9]*\).*$/\2/p' \
        | tail -1)
    # "100% tests passed, 0 tests failed out of 98"
    local pct
    pct=$(printf '%s\n' "$out" \
        | sed -n 's/^ *\([0-9][0-9]*\)% tests passed.*$/\1/p' | tail -1)
    if [ -z "$total" ] || [ -z "$pct" ]; then
        # ctest reports an empty suite as "No tests were found!!!" with rc=0
        # (verified: ctest 3.28.3, a configured tree with zero add_test calls).
        # That is a zero-test run, not a malformed log -- say so instead of
        # misreporting it as a missing summary (round 462).
        if printf '%s\n' "$out" | grep -q 'No tests were found'; then
            echo "RESULT: FAIL -- $arch: zero tests were executed (ctest reported 'No tests were found')" >&2
            return 1
        fi
        echo "RESULT: FAIL -- $arch: the run produced no CTest summary" >&2
        return 1
    fi
    if [ "$total" -eq 0 ]; then
        echo "RESULT: FAIL -- $arch: zero tests were executed" >&2
        return 1
    fi
    if [ "$rc" -ne 0 ] || [ "$pct" -ne 100 ]; then
        echo "RESULT: FAIL -- $arch: $pct% passed ($total test(s), ctest rc=$rc)" >&2
        printf '%s\n' "$out" | grep -E '^ *[0-9]+ - ' | sed 's/^ */  /' >&2
        return 1
    fi
    echo "RESULT: PASS -- $arch: $total/$total tests executed and passed"
    echo "  passed count reported by ctest: $passed"
    return 0
}

if [ "$SELFTEST" -eq 1 ]; then
    failures=0
    st_case() {
        local id="$1" want_rc="$2" want_sub="$3" ctest_rc="$4" body="$5"
        local got_rc out
        out=$(printf '%s\n' "$body")
        verdict "$ctest_rc" "$out" selftest > /tmp/.qcs.$$ 2>&1
        got_rc=$?
        if [ "$got_rc" -ne "$want_rc" ] || ! grep -q "$want_sub" /tmp/.qcs.$$; then
            echo "FAIL  $id (rc=$got_rc want=$want_rc)"
            sed 's/^/      /' /tmp/.qcs.$$
            failures=$((failures + 1))
        else
            echo "PASS  $id"
        fi
        rm -f /tmp/.qcs.$$
    }
    st_case all-pass 0 'RESULT: PASS' 0 \
        '100% tests passed, 0 tests failed out of 98'
    st_case one-fail 1 'RESULT: FAIL' 8 \
        '99% tests passed, 1 tests failed out of 98
	  41 - aead_extra (Failed)'
    st_case rc-nonzero-100pct 1 'RESULT: FAIL' 8 \
        '100% tests passed, 0 tests failed out of 98'
    st_case zero-tests 1 'zero tests' 0 \
        'Test project /tmp/nowhere
No tests were found!!!'
    st_case no-summary 1 'no CTest summary' 0 \
        'Test project /tmp/nowhere'
    st_case partial-pct 1 'RESULT: FAIL' 0 \
        '92% tests passed, 8 tests failed out of 103'
    if [ "$failures" -ne 0 ]; then
        echo "SELFTEST: FAIL -- $failures case(s) broke"
        exit 1
    fi
    echo "SELFTEST: ALL PASS -- 6/6 verdict cases held"
    exit 0
fi

# ---------------------------------------------------------------------------
# Guards
# ---------------------------------------------------------------------------
if [ ! -d "$BUILD_DIR" ]; then
    echo "error: build directory '$BUILD_DIR' does not exist." >&2
    echo "       Configure it first (scripts/build-wsl.sh release <arch> or" >&2
    echo "       scripts/maincross.sh)." >&2
    exit 3
fi
if [ ! -f "$BUILD_DIR/CMakeCache.txt" ]; then
    echo "error: '$BUILD_DIR' is not a configured CMake build." >&2
    exit 3
fi

# Fail closed if the build declares no emulator: on a host with binfmt_misc
# registered for the target, ctest would happily run the binaries natively
# through binfmt with *its* default CPU model -- a run that looks green while
# exercising a different feature set than the toolchain asked for.
EMU=$(grep -m1 '^CMAKE_CROSSCOMPILING_EMULATOR' "$BUILD_DIR/CMakeCache.txt" \
      | sed 's/^[^=]*=//')
if [ -z "$EMU" ]; then
    echo "RESULT: FAIL -- $BUILD_DIR declares no CMAKE_CROSSCOMPILING_EMULATOR" >&2
    echo "  Without it the tests either cannot run or silently run under" >&2
    echo "  binfmt_misc with an unspecified CPU model. Set the emulator in the" >&2
    echo "  toolchain file and re-configure." >&2
    exit 3
fi
EMU_BIN=$(printf '%s\n' "$EMU" | tr ';' '\n' | head -1 | xargs -r dirname_dummy 2>/dev/null || true)
EMU_BIN=$(printf '%s' "$EMU" | cut -d';' -f1)
case "$EMU_BIN" in
    /*) ;;
    *) EMU_BIN=$(command -v "$EMU_BIN" 2>/dev/null || true) ;;
esac
if [ -z "$EMU_BIN" ] || [ ! -x "$EMU_BIN" ]; then
    echo "error: emulator '$EMU_BIN' from $BUILD_DIR/CMakeCache.txt is missing" >&2
    exit 3
fi

ARCH=$(basename "$BUILD_DIR")
ARCH=${ARCH#build-}
ARCH=${ARCH#deliver-}
[ "$JOBS" = "" ] && JOBS=$(nproc 2>/dev/null || echo 4)
[ "$JOBS" -gt 8 ] && JOBS=8

CTEST_ARGS=(-j "$JOBS")
if [ -n "$EXCLUDE" ]; then
    CTEST_ARGS+=(-E "$EXCLUDE")
fi
if [ -n "$TIMEOUT" ]; then
    CTEST_ARGS+=(--timeout "$TIMEOUT")
fi
CTEST_ARGS+=(--output-on-failure)

echo "== $ARCH: suite under $(basename "$EMU_BIN") ($EMU)"
echo "== exclude: ${EXCLUDE:-(none)}  jobs: $JOBS"

run() {
    ( cd "$BUILD_DIR" && ctest "${CTEST_ARGS[@]}" ) 2>&1
}

if [ -n "$LOG" ]; then
    mkdir -p "$(dirname "$LOG")"
    OUT=$(run | tee "$LOG")
    RC=${PIPESTATUS[0]}
else
    OUT=$(run)
    RC=$?
fi

if [ "$VERBOSE" -eq 1 ]; then
    printf '%s\n' "$OUT"
fi

verdict "$RC" "$OUT" "$ARCH"
