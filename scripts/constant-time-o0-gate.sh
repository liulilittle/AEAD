#!/usr/bin/env bash
#
# Constant-time claims gate at -O0.
#
# Why a separate build: test_constant_time.c measures aead_ct_memcmp (64 bytes),
# aead_pkcs7_unpad (16 bytes) and a self-comparison control with a serialising
# lfence;rdtsc.  At -O3 both GCC and Clang vectorise the comparison loop down to
# well under one measured cycle per call (measured 0.39 cycles Clang, 0.78 GCC),
# which is below the 25-cycle cost of the timer itself, so every case correctly
# reports SKIPPED (per-call cost below timer resolution) and no claim is actually
# checked.  A green ctest there proves only that the negative control still
# catches a variable-time function.
#
# At -O0 the same calls cost ~176 cycles (ct_memcmp) and ~60 (pkcs7): the
# measurements resolve, all four cases execute, and the assertions are live.
# Verified: 40 consecutive -O0 runs green; the same build goes red when the
# effect-size floor is removed (5/25 runs) or when the self-comparison loses its
# position randomisation.
#
# This script builds that configuration and runs ctest on it, so a regression in
# either the harness or the constant-time properties fails a gate rather than
# hiding behind a SKIPPED line.
#
# Usage:
#   scripts/constant-time-o0-gate.sh [--build-dir DIR] [--log FILE]
#
set -uo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

BUILD_DIR="build/wsl-o0-constant-time"
LOG_FILE=""

usage() {
    sed -n '2,26p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
    exit "${1:-0}"
}

while [ $# -gt 0 ]; do
    case "$1" in
        --build-dir) shift; BUILD_DIR="${1:-}" ;;
        --build-dir=*) BUILD_DIR="${1#*=}" ;;
        --log) shift; LOG_FILE="${1:-}" ;;
        --log=*) LOG_FILE="${1#*=}" ;;
        -h|--help) usage 0 ;;
        *) echo "error: unknown argument '$1'" >&2; usage 2 ;;
    esac
    shift
done

cd "${ROOT_DIR}" || exit 1

if [ -n "${LOG_FILE}" ]; then
    mkdir -p "$(dirname "${LOG_FILE}")"
    exec > >(tee "${LOG_FILE}") 2>&1
fi

fail() {
    printf '\nconstant-time -O0 gate FAILED: %s\n' "$*" >&2
    exit 1
}

printf '== constant-time -O0 gate\n'
printf '== build dir: %s\n' "${BUILD_DIR}"

# --- 1/3 configure + build (a Debug build is -O0 by default) -----------------
cmake -S . -B "${BUILD_DIR}" -G Ninja \
      -DCMAKE_BUILD_TYPE=Debug \
      -DAEAD_BUILD_TESTS=ON >"${BUILD_DIR}.configure.log" 2>&1 \
    || fail "cmake configure failed (see ${BUILD_DIR}.configure.log)"
echo "== configure OK"

cmake --build "${BUILD_DIR}" --parallel >"${BUILD_DIR}.build.log" 2>&1 \
    || fail "build failed (see ${BUILD_DIR}.build.log)"
if [ "$(grep -ciE 'warning|error' "${BUILD_DIR}.build.log")" -ne 0 ]; then
    grep -iE 'warning|error' "${BUILD_DIR}.build.log" | head -20 >&2
    fail "build produced warnings or errors"
fi
echo "== build OK (0 warnings, 0 errors)"

# --- 2/3 the cases must actually MEASURE, not skip ---------------------------
BIN="${BUILD_DIR}/tests/modes/test_constant_time"
[ -x "${BIN}" ] || fail "test binary not built at ${BIN}"

# Repeated runs: a false positive from layout noise is probabilistic (measured
# 5 failing runs out of 25 when the effect-size floor is removed), so a single
# run would let such a regression through most of the time.  Five consecutive
# runs make a 20%-per-run regression fail with p >= 1 - 0.8^5 = 67%, and a
# resolved measurement is deterministic (40/40 green observed) so the repeat
# costs nothing on a healthy tree.
CT_RUNS=5
OUT="${BUILD_DIR}/constant-time-o0.out"
: >"${OUT}"
i=0
while [ "${i}" -lt "${CT_RUNS}" ]; do
    i=$((i + 1))
    printf '\n--- run %d/%d ---\n' "${i}" "${CT_RUNS}" >>"${OUT}"
    AEAD_FORCE_BACKEND=soft timeout 600 "${BIN}" >>"${OUT}" 2>&1 \
        || { tail -40 "${OUT}"; fail "test binary exited non-zero on run ${i}/${CT_RUNS}"; }

    # A SKIPPED case means the assertions did not run, which is exactly what
    # this gate exists to prevent.  PARTIAL is accepted: it reports rounds that
    # fell below the timer resolution while other rounds did resolve.
    if grep -q 'SKIPPED (per-call cost below timer resolution)' "${OUT}"; then
        grep 'SKIPPED' "${OUT}" >&2
        fail "a case was skipped at -O0; the measurement did not resolve"
    fi
done
echo "== no case skipped across ${CT_RUNS} runs (all four cases measured every run)"

# Every claim case must print a verdict line, so an early return cannot pass.
for name in 'negative control' 'self-vs-self (control)' 'aead_ct_memcmp' 'aead_pkcs7_unpad'; do
    grep -qF "${name}" "${OUT}" || fail "case '${name}' produced no verdict"
done
echo "== all four cases reported a verdict"

# --- 3/3 ctest -----------------------------------------------------------------
ctest --test-dir "${BUILD_DIR}" -R '^constant_time$' --output-on-failure \
    >"${BUILD_DIR}.ctest.log" 2>&1 \
    || { cat "${BUILD_DIR}.ctest.log"; fail "ctest failed"; }
grep -qE '100% tests passed, 0 tests failed out of 1' "${BUILD_DIR}.ctest.log" \
    || { cat "${BUILD_DIR}.ctest.log"; fail "ctest did not report a full pass"; }
echo "== ctest OK"

printf '\nconstant-time -O0 gate PASSED\n'
exit 0
