#!/usr/bin/env bash
#
# One-shot build of every supported configuration, plus the QEMU matrix.
#
# Usage:
#   scripts/build-all.sh [--no-qemu] [--no-msvc] [--quick] [--keep-going]
#
# Stages:
#   1. gcc  release native            build/wsl-release-native
#   2. clang release native           build/wsl-release-native-clang
#   3. gcc  debug   native + ASan+UBSan  build/wsl-debug-native-san
#   4. gcc  release aarch64 (cross)   build/wsl-release-aarch64
#   5. clang release aarch64 (cross)  build/wsl-release-aarch64-clang   (optional)
#   6. qemu smoke (link check)        scripts/qemu-smoke.sh
#   7. qemu feature matrix            scripts/qemu-matrix.sh
#   8. scanner capability (positive control) scripts/verify-scanner-capability.sh
#   9. backend verification + gate    scripts/qemu-verify-backend.sh --positive-control
#  10. s390x big-endian gate          scripts/build-s390x-endian.sh
#  11. MSVC (via powershell, optional) scripts/build-msvc.ps1
#
# Any stage failure makes the script exit non-zero. With --keep-going the
# remaining stages still run so that a single report shows every problem.
#
# --quick skips the sanitizer, the clang aarch64 cross build, the s390x
# big-endian cross stage (slow: full cross-compile + emulated run) and the MSVC
# build.
#
set -uo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

RUN_QEMU=1
RUN_MSVC=1
QUICK=0
KEEP_GOING=0

usage() {
    sed -n '2,25p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
    exit "${1:-0}"
}

while [ $# -gt 0 ]; do
    case "$1" in
        --no-qemu)    RUN_QEMU=0 ;;
        --no-msvc)    RUN_MSVC=0 ;;
        --quick)      QUICK=1 ;;
        --keep-going) KEEP_GOING=1 ;;
        -h|--help)    usage 0 ;;
        *) echo "error: unknown argument '$1'" >&2; usage 2 ;;
    esac
    shift
done

FAILED_STAGES=()
PASSED_STAGES=()

run_stage() {
    local name="$1"
    shift
    printf '\n============================================================\n'
    printf '== STAGE: %s\n' "${name}"
    printf '== CMD  : %s\n' "$*"
    printf '============================================================\n'

    if "$@"; then
        PASSED_STAGES+=("${name}")
        printf '== STAGE OK: %s\n' "${name}"
        return 0
    fi

    local rc=$?
    FAILED_STAGES+=("${name} (rc=${rc})")
    printf '== STAGE FAILED: %s (rc=%d)\n' "${name}" "${rc}"
    if [ "${KEEP_GOING}" -eq 1 ]; then
        return 0
    fi
    summary
    exit "${rc}"
}

summary() {
    printf '\n============================================================\n'
    printf '== SUMMARY\n'
    printf '============================================================\n'
    local s
    for s in "${PASSED_STAGES[@]+"${PASSED_STAGES[@]}"}"; do
        printf '  PASS  %s\n' "${s}"
    done
    for s in "${FAILED_STAGES[@]+"${FAILED_STAGES[@]}"}"; do
        printf '  FAIL  %s\n' "${s}"
    done
    printf '  passed: %d  failed: %d\n' \
        "${#PASSED_STAGES[@]}" "${#FAILED_STAGES[@]}"
}

cd "${ROOT_DIR}" || exit 1
chmod +x scripts/*.sh 2>/dev/null || true

# ---------------------------------------------------------------------------
# Tool availability
# ---------------------------------------------------------------------------
have_gcc=0; have_clang=0; have_cross=0; have_qemu=0
command -v gcc >/dev/null 2>&1 && have_gcc=1
command -v clang >/dev/null 2>&1 && have_clang=1
command -v aarch64-linux-gnu-gcc >/dev/null 2>&1 && have_cross=1
command -v qemu-x86_64 >/dev/null 2>&1 && have_qemu=1

if [ "${have_gcc}" -eq 0 ]; then
    echo "error: gcc not found in PATH" >&2
    exit 3
fi
if [ "${have_cross}" -eq 0 ]; then
    echo "error: aarch64-linux-gnu-gcc not found in PATH" >&2
    echo "       apt install gcc-aarch64-linux-gnu" >&2
    exit 3
fi

# ---------------------------------------------------------------------------
# Build stages
# ---------------------------------------------------------------------------
run_stage "gcc release native"   ./scripts/build-wsl.sh release native

if [ "${have_clang}" -eq 1 ]; then
    run_stage "clang release native" ./scripts/build-wsl.sh release native --compiler clang
else
    echo "== skipping clang: not installed"
fi

if [ "${QUICK}" -eq 0 ]; then
    run_stage "gcc debug native + ASan/UBSan" ./scripts/build-wsl.sh debug native --sanitize
fi

run_stage "gcc release aarch64" ./scripts/build-wsl.sh release aarch64

# ---------------------------------------------------------------------------
# Shipped-configuration gate (AEAD_BUILD_TESTS=OFF)
#
# This stage exists because a defect lived here undetected: aead_backend_announce()
# had a body of only AEAD_BACKEND_REPORT(...), which expands to ((void)0) when the
# test hooks are off, so `backend` became an unused parameter and -Werror failed the
# build.  EVERY release build of the library was broken while all 35 ctest targets
# stayed green, because the test configuration is the only one the suite ever builds.
# A test configuration cannot validate a shipped configuration, so the shipped one
# gets its own stage.
# ---------------------------------------------------------------------------
run_stage "gcc release native (tests OFF)" ./scripts/build-wsl.sh release native --no-tests

if [ "${QUICK}" -eq 0 ] && [ "${have_clang}" -eq 1 ]; then
    if clang --target=aarch64-linux-gnu -march=armv8-a+crypto -E - </dev/null >/dev/null 2>&1; then
        echo "== clang aarch64 target available, building the optional clang cross variant"
        CROSS_CLANG_OK=1
    else
        echo "== clang cannot target aarch64 here (no sysroot), skipping"
        CROSS_CLANG_OK=0
    fi
    if [ "${CROSS_CLANG_OK}" -eq 1 ]; then
        ( cmake -S . -B build/wsl-release-aarch64-clang -G Ninja \
              -DCMAKE_BUILD_TYPE=Release \
              -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-aarch64-clang.cmake \
              -DAEAD_BUILD_TESTS=ON -DAEAD_BUILD_BENCH=ON \
              -DAEAD_STRICT_WARNINGS=ON \
          && cmake --build build/wsl-release-aarch64-clang --parallel \
          && ctest --test-dir build/wsl-release-aarch64-clang --output-on-failure )
        if [ $? -ne 0 ]; then
            FAILED_STAGES+=("clang release aarch64 (optional)")
            if [ "${KEEP_GOING}" -eq 0 ]; then summary; exit 1; fi
        else
            PASSED_STAGES+=("clang release aarch64 (optional)")
        fi
    fi
fi

# ---------------------------------------------------------------------------
# QEMU stages
# ---------------------------------------------------------------------------
if [ "${RUN_QEMU}" -eq 1 ]; then
    if [ "${have_qemu}" -eq 1 ]; then
        run_stage "qemu smoke (link check)" ./scripts/qemu-smoke.sh --log build/qemu-smoke.log
        run_stage "qemu matrix (soft x auto x all CPUs)" ./scripts/qemu-matrix.sh --log build/qemu-matrix.log
        run_stage "scanner capability (positive control)" ./scripts/verify-scanner-capability.sh
        run_stage "SIGILL classification selftest" ./scripts/qemu-sigill-selftest.sh
        run_stage "REFUSED expectation selftest" ./scripts/qemu-refused-selftest.sh
        run_stage "NOISY expectation selftest" ./scripts/qemu-noisy-selftest.sh
        run_stage "SLOW expectation selftest" ./scripts/qemu-slow-selftest.sh
        run_stage "backend gate selftest" ./scripts/backend-gate-selftest.sh
        # Step 3 of the backend verifier is a HARD GATE by default. The library
        # does not call aead_backend_report() yet, so this stage passes an
        # explicit, loudly-banner'd waiver. Remove the flag (and this comment)
        # as soon as the dispatcher reports its backend.
        #
        # --no-static: the static scan covers every instruction in libaead.a,
        # including kernels the CPU never executes.  aead_dispatch.c references
        # every accelerated backend table, so linking the dispatch into
        # test_smoke makes the static scan report thousands of hits for a
        # multi-backend library (8600+ measured) -- that is the design, not a
        # leak.  The property this stage must prove is "no AES/AVX instruction
        # is EXECUTED on a baseline CPU", which is exactly the dynamic scan.
        # (The static scan remains available for the positive control and for
        # AVX-512/GFNI, which qemu-user cannot execute; see
        # scripts/verify-scanner-capability.sh.)
        echo "== NOTE: backend verification runs with --allow-missing-backend-report"
        echo "         because the library has no aead_backend_report() call yet."
        echo "         The default (no flag) is FAIL; see the gate selftest above."
        echo "== NOTE: --no-static because the static scan sees every kernel in the"
        echo "         multi-backend library (dead code included); the dynamic scan"
        echo "         is the property under test (no ISA executed on a baseline CPU)."
        run_stage "qemu backend verification (waived gate)" \
            ./scripts/qemu-verify-backend.sh --positive-control \
            --allow-missing-backend-report --no-static
    else
        echo "== skipping QEMU stages: qemu-x86_64 not installed (apt install qemu-user)"
    fi
fi

# ---------------------------------------------------------------------------
# s390x big-endian stage
#
# Every other stage targets a little-endian architecture, so this is the only
# place a host-byte-order assumption can be caught. It is a cross build plus an
# emulated run, hence it is skipped by --quick. The script itself prints
# SKIPPED and exits 0 when the s390x toolchain is absent, so this stage never
# blocks an environment that cannot build it. --no-qemu also skips it: it needs
# qemu-s390x.
# ---------------------------------------------------------------------------
if [ "${QUICK}" -eq 0 ] && [ "${RUN_QEMU}" -eq 1 ]; then
    run_stage "s390x big-endian" ./scripts/build-s390x-endian.sh --log build/s390x-endian.log
else
    echo "== skipping s390x big-endian stage: $([ "${QUICK}" -eq 1 ] && echo '--quick' || echo '--no-qemu')"
fi

# ---------------------------------------------------------------------------
# MSVC stage (Windows host)
# ---------------------------------------------------------------------------
if [ "${RUN_MSVC}" -eq 1 ] && [ "${QUICK}" -eq 0 ]; then
    PS_EXE=""
    for cand in powershell.exe pwsh.exe /mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe; do
        if command -v "${cand}" >/dev/null 2>&1; then PS_EXE="${cand}"; break; fi
    done
    if [ -n "${PS_EXE}" ] && [ -d /mnt/c ]; then
        if command -v wslpath >/dev/null 2>&1; then
            WIN_SCRIPT="$(wslpath -w "${ROOT_DIR}/scripts/build-msvc.ps1")"
            WIN_ROOT="$(wslpath -w "${ROOT_DIR}")"
        else
            WIN_SCRIPT="$(printf '%s' "${ROOT_DIR}/scripts/build-msvc.ps1" | sed 's#^/mnt/\([a-z]\)/#\1:/#; s#/#\\#g')"
            WIN_ROOT="$(printf '%s' "${ROOT_DIR}" | sed 's#^/mnt/\([a-z]\)/#\1:/#; s#/#\\#g')"
        fi
        run_stage "msvc x64 (cl.exe)" \
            "${PS_EXE}" -NoProfile -ExecutionPolicy Bypass \
            -File "${WIN_SCRIPT}" -Root "${WIN_ROOT}" -RunTests
    else
        echo "== skipping MSVC stage: no powershell.exe reachable from WSL"
    fi
fi

# ---------------------------------------------------------------------------
# Result
# ---------------------------------------------------------------------------
summary
if [ "${#FAILED_STAGES[@]}" -ne 0 ]; then
    printf '\nRESULT: FAIL\n'
    exit 1
fi
printf '\nRESULT: PASS\n'
exit 0
