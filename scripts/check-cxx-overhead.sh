#!/usr/bin/env bash
#
# Prove the C++ facade adds no measurable cost over the C API.
#
# Runs tests/cxx/bench_cxx_overhead at 64 KiB and 8 KiB and
# asserts the worst per-operation delta is below 2%.  The benchmark itself
# does the A/B/B/A interleaving and the warm-up; this script only builds it,
# runs it on an idle machine and applies the threshold.
#
# Usage: scripts/check-cxx-overhead.sh [--build-dir DIR] [--reps N   (default 31)]
#
# Exit codes: 0 = within 2%, 1 = above 2% or the run failed, 2 = build failed.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
# Round 580: the default used to be .opencode/tmp/b-cxx/build, which nothing
# configures -- `cmake --build` cannot create a tree, so the documented
# no-argument invocation always failed with "build failed" (rc=2).  Align with
# the convention already used by scripts/perf-floor-gate.sh: the release tree.
BUILD_DIR="${ROOT_DIR}/build/wsl-release-native"
REPS=31

while [ $# -gt 0 ]; do
    case "$1" in
        --build-dir) shift; BUILD_DIR="${1:-}" ;;
        --build-dir=*) BUILD_DIR="${1#*=}" ;;
        --reps) shift; REPS="${1:-9}" ;;
        --reps=*) REPS="${1#*=}" ;;
        -h|--help) sed -n '2,13p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) echo "error: unknown argument '$1'" >&2; exit 2 ;;
    esac
    shift
done

BENCH="${BUILD_DIR}/tests/cxx/bench_cxx_overhead"

if [ ! -x "${BENCH}" ]; then
    echo "== building bench_cxx_overhead in ${BUILD_DIR}"
    if ! cmake --build "${BUILD_DIR}" --parallel --target bench_cxx_overhead; then
        echo "error: build failed" >&2
        exit 2
    fi
fi

fail=0
for size in 65536 8192; do
    echo "== ${size} bytes, median of ${REPS}"
    if ! "${BENCH}" "${size}" "${REPS}"; then
        fail=1
    fi
    echo
done

if [ "${fail}" -ne 0 ]; then
    echo "RESULT: FAIL -- C++ facade overhead exceeded 2%"
    exit 1
fi
echo "RESULT: PASS -- C++ facade overhead within 2% at both sizes"
