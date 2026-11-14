#!/usr/bin/env bash
#
# Build and run the QEMU link smoke test.
#
# tests/qemu_smoke/qemu_smoke.c does not touch the aead library at all: it only
# exercises the toolchain and the emulator (CPUID/HWCAP reporting, 64x64->128
# multiplication, a 1 KiB copy). If this fails, the QEMU matrix is not usable
# and any later crypto failure is not attributable to the crypto code.
#
# Usage:
#   scripts/qemu-smoke.sh [--compiler gcc|clang] [--log <file>] [--verbose]
#
# Output binaries:
#   build/qemu-smoke/qemu_smoke_x86_64
#   build/qemu-smoke/qemu_smoke_aarch64
#
# Every CPU model used by scripts/qemu-matrix.sh is exercised, so this script
# is a prerequisite check for the matrix.
#
set -uo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
OUT_DIR="${ROOT_DIR}/build/qemu-smoke"
SRC="${ROOT_DIR}/tests/qemu_smoke/qemu_smoke.c"

COMPILER="gcc"
LOG_FILE=""
VERBOSE=0

X86_CPUS=(qemu64 Nehalem Westmere Haswell Skylake-Client Skylake-Server max)
ARM_CPUS=(cortex-a53 cortex-a72 cortex-a76 max)

usage() {
    sed -n '2,24p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
    exit "${1:-0}"
}

while [ $# -gt 0 ]; do
    case "$1" in
        --compiler)  shift; COMPILER="${1:-}" ;;
        --compiler=*) COMPILER="${1#*=}" ;;
        --log)       shift; LOG_FILE="${1:-}" ;;
        --log=*)     LOG_FILE="${1#*=}" ;;
        --verbose|-v) VERBOSE=1 ;;
        -h|--help)   usage 0 ;;
        *) echo "error: unknown argument '$1'" >&2; usage 2 ;;
    esac
    shift
done

case "${COMPILER}" in gcc|clang) ;; *) echo "error: bad compiler '${COMPILER}'" >&2; exit 2 ;; esac

log() {
    if [ -n "${LOG_FILE}" ]; then
        printf '%s\n' "$*" >> "${LOG_FILE}"
    fi
    printf '%s\n' "$*"
}

if [ -n "${LOG_FILE}" ]; then
    mkdir -p "$(dirname "${LOG_FILE}")"
    : > "${LOG_FILE}"
fi

[ -f "${SRC}" ] || { echo "error: missing ${SRC}" >&2; exit 3; }
mkdir -p "${OUT_DIR}"

if ! command -v qemu-x86_64 >/dev/null 2>&1; then
    echo "error: qemu-x86_64 not found in PATH (apt install qemu-user)" >&2
    exit 3
fi
if ! command -v qemu-aarch64 >/dev/null 2>&1; then
    echo "error: qemu-aarch64 not found in PATH (apt install qemu-user)" >&2
    exit 3
fi

FAILED=0
TOTAL=0
PASSED=0

# ---------------------------------------------------------------------------
# Build
# ---------------------------------------------------------------------------
X86_BIN="${OUT_DIR}/qemu_smoke_x86_64"
ARM_BIN="${OUT_DIR}/qemu_smoke_aarch64"

log "== qemu-smoke: building"

case "${COMPILER}" in
    gcc)
        CC_BIN=gcc
        CROSS_CC_BIN=aarch64-linux-gnu-gcc
        ;;
    clang)
        CC_BIN=clang
        CROSS_CC_BIN=clang
        ;;
esac

# Deliberately minimal flags: -O1 only. Any ISA flag here would defeat the
# purpose of the smoke test.
if ! "${CC_BIN}" -O1 -std=c99 -Wall -Wextra -Werror -Wpedantic \
        -o "${X86_BIN}" "${SRC}" 2>"${OUT_DIR}/build-x86.log"; then
    log "   x86_64 build FAILED"
    sed 's/^/     ! /' "${OUT_DIR}/build-x86.log"
    exit 3
fi
log "   x86_64 build: OK (${CC_BIN})"

ARM_CC_ARGS=(-O1 -std=c99 -Wall -Wextra -Werror -Wpedantic -march=armv8-a)
if [ "${COMPILER}" = "clang" ]; then
    ARM_CC_ARGS+=(--target=aarch64-linux-gnu --sysroot=/usr/aarch64-linux-gnu
                  -fuse-ld=lld -L/usr/aarch64-linux-gnu/lib)
fi
if ! "${CROSS_CC_BIN}" "${ARM_CC_ARGS[@]}" -o "${ARM_BIN}" "${SRC}" \
        2>"${OUT_DIR}/build-arm.log"; then
    log "   aarch64 build FAILED"
    sed 's/^/     ! /' "${OUT_DIR}/build-arm.log"
    exit 3
fi
log "   aarch64 build: OK (${CROSS_CC_BIN})"
log ""

# ---------------------------------------------------------------------------
# Run
# ---------------------------------------------------------------------------
run_one() {
    local arch="$1" cpu="$2" bin="$3"
    local rc out err
    out="$(mktemp)"; err="$(mktemp)"

    TOTAL=$((TOTAL + 1))
    if [ "${arch}" = "x86_64" ]; then
        { timeout 60 qemu-x86_64 -cpu "${cpu}" "${bin}" >"${out}" 2>"${err}"; } 2>/dev/null
        rc=$?
    else
        { timeout 60 qemu-aarch64 -L /usr/aarch64-linux-gnu -cpu "${cpu}" "${bin}" \
            >"${out}" 2>"${err}"; } 2>/dev/null
        rc=$?
    fi

    local verdict
    if [ "${rc}" -eq 0 ] && grep -q 'qemu smoke: PASS' "${out}"; then
        verdict="PASS"
        PASSED=$((PASSED + 1))
    elif [ "${rc}" -eq 132 ]; then
        verdict="SIGILL"
        FAILED=$((FAILED + 1))
    else
        verdict="FAIL(${rc})"
        FAILED=$((FAILED + 1))
    fi

    printf '%-8s %-16s %s\n' "${arch}" "${cpu}" "${verdict}"
    if [ -n "${LOG_FILE}" ]; then
        printf '%-8s %-16s %s\n' "${arch}" "${cpu}" "${verdict}" >> "${LOG_FILE}"
    fi

    if [ "${VERBOSE}" -eq 1 ]; then
        sed 's/^/     | /' "${out}"
        sed 's/^/     ! /' "${err}"
    elif [ "${verdict}" != "PASS" ]; then
        sed 's/^/     ! /' "${err}" | head -5
    fi

    rm -f "${out}" "${err}"
}

log "ARCH     CPU              RESULT"
for cpu in "${X86_CPUS[@]}"; do
    run_one x86_64 "${cpu}" "${X86_BIN}"
done
for cpu in "${ARM_CPUS[@]}"; do
    run_one aarch64 "${cpu}" "${ARM_BIN}"
done

log ""
log "----- summary -----"
log "cases  : ${TOTAL}"
log "passed : ${PASSED}"
log "failed : ${FAILED}"

if [ "${FAILED}" -ne 0 ] || [ "${PASSED}" -ne "${TOTAL}" ]; then
    log "RESULT: FAIL"
    exit 1
fi

log "RESULT: PASS"
exit 0
