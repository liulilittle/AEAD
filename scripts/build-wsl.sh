#!/usr/bin/env bash
#
# Configure and build the library plus the test suite with CMake + Ninja.
#
# Usage:
#   scripts/build-wsl.sh [debug|release] [native|aarch64|s390x|riscv64|mips64
#                        |loongarch64|ppc64le] [--sanitize]
#                        [--compiler gcc|clang] [--clean] [--jobs N]
#                        [--no-tests] [--build-only]
#
# Output directory:
#   build/wsl-<mode>-<arch>          (gcc, the default)
#   build/wsl-<mode>-<arch>-clang    (when --compiler clang is used)
#   build/wsl-<mode>-<arch>[-clang]-san  (when --sanitize is used)
#   build/wsl-<mode>-<arch>-shipped  (when --no-tests is used)
#
# --no-tests configures the SHIPPED product (AEAD_BUILD_TESTS=OFF): no test
# executables, no test hooks, no bench.  This is a different translation of the
# library -- test-only code paths and the AEAD_TESTING macro are absent -- so it
# catches defects a test build cannot, for example an unused parameter that only
# becomes unused once the reporting macro compiles away.  ctest is skipped
# because there is nothing to run.
#
# --build-only compiles the full test-enabled tree (harness included) but does
# not run ctest.  This is for cross toolchains whose binaries cannot execute on
# the host: CI still gets strict-warning coverage of every translation unit,
# including the shared test harness, without needing an emulator.
#
# The script is idempotent: re-running it reconfigures the existing build tree
# and rebuilds only what changed. A cached tree produced by a different
# generator or a different compiler is recreated instead of silently reused.
#
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

MODE="release"
ARCH="native"
COMPILER="gcc"
SANITIZE=0
CLEAN=0
JOBS=""
NO_TESTS=0
BUILD_ONLY=0

usage() {
    sed -n '2,28p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
    exit "${1:-0}"
}

while [ $# -gt 0 ]; do
    case "$1" in
        debug|release)   MODE="$1" ;;
        native|aarch64|riscv64|mips64|loongarch64|s390x|ppc64le) ARCH="$1" ;;
        --sanitize)      SANITIZE=1 ;;
        --no-tests)      NO_TESTS=1 ;;
        --build-only)    BUILD_ONLY=1 ;;
        --clean)         CLEAN=1 ;;
        --compiler)      shift; COMPILER="${1:-}" ;;
        --compiler=*)    COMPILER="${1#*=}" ;;
        --jobs)          shift; JOBS="${1:-}" ;;
        --jobs=*)        JOBS="${1#*=}" ;;
        -h|--help)       usage 0 ;;
        *) echo "error: unknown argument '$1'" >&2; usage 1 ;;
    esac
    shift
done

case "${MODE}" in debug|release) ;; *) echo "error: bad mode '${MODE}'" >&2; exit 2 ;; esac
case "${ARCH}" in native|aarch64|riscv64|mips64|loongarch64|s390x|ppc64le) ;; *) echo "error: bad arch '${ARCH}'" >&2; exit 2 ;; esac
case "${COMPILER}" in gcc|clang) ;; *) echo "error: bad compiler '${COMPILER}'" >&2; exit 2 ;; esac

BUILD_DIR_NAME="wsl-${MODE}-${ARCH}"
if [ "${COMPILER}" = "clang" ]; then
    BUILD_DIR_NAME="${BUILD_DIR_NAME}-clang"
fi
if [ "${SANITIZE}" -eq 1 ]; then
    BUILD_DIR_NAME="${BUILD_DIR_NAME}-san"
fi
if [ "${NO_TESTS}" -eq 1 ]; then
    BUILD_DIR_NAME="${BUILD_DIR_NAME}-shipped"
fi

BUILD_DIR="${ROOT_DIR}/build/${BUILD_DIR_NAME}"
CACHE_FILE="${BUILD_DIR}/CMakeCache.txt"

if [ "${CLEAN}" -eq 1 ] && [ -d "${BUILD_DIR}" ]; then
    echo "== cleaning ${BUILD_DIR}"
    rm -rf "${BUILD_DIR}"
fi

if [ -f "${CACHE_FILE}" ]; then
    cached_gen="$(sed -n 's/^CMAKE_GENERATOR:INTERNAL=//p' "${CACHE_FILE}" | head -n1)"
    cached_cc="$(sed -n 's/^CMAKE_C_COMPILER:FILEPATH=//p' "${CACHE_FILE}" | head -n1)"
    if [ "${cached_gen}" != "Ninja" ]; then
        echo "== cached generator '${cached_gen}' != Ninja, recreating build dir"
        rm -rf "${BUILD_DIR}"
    elif [ -n "${cached_cc}" ]; then
        case "${COMPILER}" in
            gcc)   want_cc="gcc" ;;
            clang) want_cc="clang" ;;
        esac
        case "${cached_cc}" in
            *clang*) have_cc="clang" ;;
            *gcc*)   have_cc="gcc" ;;
            *)       have_cc="unknown" ;;
        esac
        if [ "${have_cc}" != "${want_cc}" ]; then
            echo "== cached compiler '${cached_cc}' != ${want_cc}, recreating build dir"
            rm -rf "${BUILD_DIR}"
        fi
    fi
fi

mkdir -p "${BUILD_DIR}"

case "${ARCH}" in
    aarch64)
        if ! command -v aarch64-linux-gnu-gcc >/dev/null 2>&1; then
            echo "error: aarch64-linux-gnu-gcc not found in PATH" >&2
            exit 3
        fi
        TOOLCHAIN_ARGS=(-DCMAKE_TOOLCHAIN_FILE="${ROOT_DIR}/cmake/toolchain-aarch64-linux-gnu.cmake")
        ;;
    riscv64)
        if ! command -v riscv64-linux-gnu-gcc >/dev/null 2>&1; then
            echo "error: riscv64-linux-gnu-gcc not found in PATH" >&2
            exit 3
        fi
        TOOLCHAIN_ARGS=(-DCMAKE_TOOLCHAIN_FILE="${ROOT_DIR}/cmake/toolchain-riscv64-linux-gnu.cmake")
        ;;
    s390x)
        if ! command -v s390x-linux-gnu-gcc >/dev/null 2>&1; then
            echo "error: s390x-linux-gnu-gcc not found in PATH" >&2
            exit 3
        fi
        TOOLCHAIN_ARGS=(-DCMAKE_TOOLCHAIN_FILE="${ROOT_DIR}/cmake/toolchain-s390x-linux-gnu.cmake")
        ;;
    mips64)
        if ! command -v mips64-linux-gnuabi64-gcc >/dev/null 2>&1; then
            echo "error: mips64-linux-gnuabi64-gcc not found in PATH" >&2
            exit 3
        fi
        TOOLCHAIN_ARGS=(-DCMAKE_TOOLCHAIN_FILE="${ROOT_DIR}/cmake/toolchain-mips64-linux-gnuabi64.cmake")
        ;;
    loongarch64)
        if ! command -v loongarch64-linux-gnu-gcc >/dev/null 2>&1; then
            echo "error: loongarch64-linux-gnu-gcc not found in PATH" >&2
            exit 3
        fi
        TOOLCHAIN_ARGS=(-DCMAKE_TOOLCHAIN_FILE="${ROOT_DIR}/cmake/toolchain-loongarch64-linux-gnu.cmake")
        ;;
    ppc64le)
        if ! command -v powerpc64le-linux-gnu-gcc >/dev/null 2>&1; then
            echo "error: powerpc64le-linux-gnu-gcc not found in PATH" >&2
            exit 3
        fi
        TOOLCHAIN_ARGS=(-DCMAKE_TOOLCHAIN_FILE="${ROOT_DIR}/cmake/toolchain-ppc64le-linux-gnu.cmake")
        ;;
    *)
        TOOLCHAIN_ARGS=()
        ;;
esac

if [ "${MODE}" = "debug" ]; then
    BUILD_TYPE="Debug"
else
    BUILD_TYPE="Release"
fi

CMAKE_ARGS=(
    -S "${ROOT_DIR}"
    -B "${BUILD_DIR}"
    -G Ninja
    "-DCMAKE_BUILD_TYPE=${BUILD_TYPE}"
    "-DAEAD_BUILD_TESTS=$([ "${NO_TESTS}" -eq 1 ] && echo OFF || echo ON)"
    "-DAEAD_BUILD_BENCH=$([ "${NO_TESTS}" -eq 1 ] && echo OFF || echo ON)"
    -DAEAD_STRICT_WARNINGS=ON
    "-DAEAD_SANITIZE=$([ "${SANITIZE}" -eq 1 ] && echo ON || echo OFF)"
)

if [ "${#TOOLCHAIN_ARGS[@]}" -gt 0 ]; then
    CMAKE_ARGS+=("${TOOLCHAIN_ARGS[@]}")
fi

echo "== configure: mode=${MODE} arch=${ARCH} compiler=${COMPILER} sanitize=${SANITIZE}"
echo "   build dir: ${BUILD_DIR}"

if [ "${COMPILER}" = "clang" ]; then
    export CC=clang
    export CXX=clang++
else
    export CC=gcc
    export CXX=g++
fi

cmake "${CMAKE_ARGS[@]}"

BUILD_ARGS=(--build "${BUILD_DIR}" --parallel)
if [ -n "${JOBS}" ]; then
    BUILD_ARGS=(--build "${BUILD_DIR}" --parallel "${JOBS}")
fi

echo "== build"
cmake "${BUILD_ARGS[@]}"

echo "== ctest"
if [ "${NO_TESTS}" -eq 1 ]; then
    echo "   (shipped configuration: AEAD_BUILD_TESTS=OFF, nothing to run)"
elif [ "${BUILD_ONLY}" -eq 1 ]; then
    echo "   (build-only: cross binaries cannot execute on this host)"
elif [ "${ARCH}" = "aarch64" ]; then
    echo "   (cross build: tests are executed through qemu-aarch64 via CMAKE_CROSSCOMPILING_EMULATOR)"
    ctest --test-dir "${BUILD_DIR}" --output-on-failure
else
    ctest --test-dir "${BUILD_DIR}" --output-on-failure
fi

echo "== done: ${BUILD_DIR}"
