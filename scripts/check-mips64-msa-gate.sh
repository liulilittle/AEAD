#!/usr/bin/env bash
#
# MIPS64 MSA gate: the AES kernels must be correct on both a CPU that executes
# MSA and one that does not.
#
# Why this gate exists
# --------------------
# mips64.c publishes MSA AES kernels behind a one-time runtime probe.  A qemu
# model without MSA does NOT raise SIGILL for the MSA encoding -- it treats the
# instruction as a no-op -- so "the program did not crash" proves nothing, and a
# probe that only tests survival would report MSA present and then run AES with
# every vector operation silently dropped.  The only evidence that separates the
# two paths is the KAT outcome under both CPU models:
#
#   * Loongson-3A4000   executes MSA; the probe must return READY and the MSA
#                       kernels must pass.
#   * MIPS64R2-generic  ignores MSA; the probe must return ABSENT and the
#                       portable kernels must pass.
#
# A probe that decides the wrong way shows up as a failure in exactly one of the
# two rows, which is why both are required.
#
# Usage:
#   scripts/check-mips64-msa-gate.sh [--build-dir DIR] [--log FILE]
#                                    [--msa-cpu CPU] [--nom SSA-CPU CPU] [--list]
#
# Environment (dynamic configuration, all optional):
#   AEAD_MIPS64_QEMU      emulator        (default qemu-mips64)
#   AEAD_MIPS64_SYSROOT   emulator -L dir (default /usr/mips64-linux-gnuabi64)
#   AEAD_MIPS64_MSA_CPU   CPU with MSA    (default Loongson-3A4000)
#   AEAD_MIPS64_NOMSA_CPU CPU without MSA (default MIPS64R2-generic)
#   AEAD_MIPS64_BUILD     build directory (default build/sp4-mips64)
#
# Exit status:
#   0  both rows pass, or the emulator/build is absent (prints SKIPPED, so a
#      host without the MIPS64 cross toolchain is not blocked)
#   1  at least one row failed
#   2  usage error
#
set -uo pipefail

ROOT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)

QEMU_BIN="${AEAD_MIPS64_QEMU:-qemu-mips64}"
SYSROOT="${AEAD_MIPS64_SYSROOT:-/usr/mips64-linux-gnuabi64}"
MSA_CPU="${AEAD_MIPS64_MSA_CPU:-Loongson-3A4000}"
NOMSA_CPU="${AEAD_MIPS64_NOMSA_CPU:-MIPS64R2-generic}"
BUILD_DIR="${AEAD_MIPS64_BUILD:-${ROOT_DIR}/build/sp4-mips64}"
LOG=""
LIST=0

usage() {
    sed -n '2,42p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
    exit 2
}

while [ $# -gt 0 ]; do
    case "$1" in
        --build-dir) shift; BUILD_DIR="${1:-}" ;;
        --build-dir=*) BUILD_DIR="${1#*=}" ;;
        --log) shift; LOG="${1:-}" ;;
        --log=*) LOG="${1#*=}" ;;
        --msa-cpu) shift; MSA_CPU="${1:-}" ;;
        --msa-cpu=*) MSA_CPU="${1#*=}" ;;
        --nomsa-cpu) shift; NOMSA_CPU="${1:-}" ;;
        --nomsa-cpu=*) NOMSA_CPU="${1#*=}" ;;
        --list) LIST=1 ;;
        -h|--help) usage ;;
        *) echo "error: unknown argument '$1'" >&2; usage ;;
    esac
    shift
done

BIN="${BUILD_DIR}/tests/sp4/test_sp4_kat"

if [ "${LIST}" -eq 1 ]; then
    echo "emulator : ${QEMU_BIN}"
    echo "sysroot  : ${SYSROOT}"
    echo "msa cpu  : ${MSA_CPU}"
    echo "nomsa cpu: ${NOMSA_CPU}"
    echo "build dir: ${BUILD_DIR}"
    echo "binary   : ${BIN}"
    exit 0
fi

if ! command -v "${QEMU_BIN}" >/dev/null 2>&1; then
    echo "SKIPPED: ${QEMU_BIN} not in PATH"
    exit 0
fi
if [ ! -f "${BIN}" ]; then
    echo "SKIPPED: ${BIN} not built (configure with -DAEAD_ARCH_MIPS64=ON)"
    exit 0
fi

run_row() {
    local cpu="$1" label="$2" out rc summary
    out=$("${QEMU_BIN}" -L "${SYSROOT}" -cpu "${cpu}" "${BIN}" 2>&1)
    rc=$?
    summary=$(printf '%s\n' "$out" | grep -E '^harness: [0-9]+ run' | tail -1)
    printf '  %-8s %-20s rc=%d  %s\n' "${label}" "${cpu}" "${rc}" "${summary:-<no harness summary>}"
    if [ -n "${LOG}" ]; then
        {
            printf '==== %s (%s) rc=%d ====\n' "${label}" "${cpu}" "${rc}"
            printf '%s\n' "$out"
        } >> "${LOG}"
    fi
    if [ "${rc}" -ne 0 ]; then
        printf '%s\n' "$out" | grep -E 'FAILED|^\[  FAILED' | sed 's/^/    /' >&2
        return 1
    fi
    if ! printf '%s\n' "$summary" | grep -qE ' 0 failed'; then
        printf '%s\n' "$out" | tail -20 | sed 's/^/    /' >&2
        return 1
    fi
    return 0
}

echo "== mips64 MSA gate: ${BIN}"
if [ -n "${LOG}" ]; then
    mkdir -p "$(dirname "${LOG}")"
    : > "${LOG}"
fi

FAIL=0
run_row "${MSA_CPU}"   "MSA"   || FAIL=1
run_row "${NOMSA_CPU}" "no-MSA" || FAIL=1

if [ "${FAIL}" -ne 0 ]; then
    echo "RESULT: FAIL -- the MSA path and the portable fallback must both pass"
    exit 1
fi
echo "RESULT: PASS -- MSA kernels pass on ${MSA_CPU}; fallback passes on ${NOMSA_CPU}"
exit 0
