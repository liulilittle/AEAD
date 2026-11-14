#!/usr/bin/env bash
#
# One-shot build of every supported configuration, plus the QEMU matrix.
#
# Usage:
#   scripts/build-all.sh [--no-qemu] [--no-msvc] [--no-tree-coverage] [--quick] [--keep-going]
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
#  11. arm32/riscv64/loongarch64/ppc64le/mips64 suites under qemu
#                                     scripts/qemu-cross-suite.sh
#  12. MSVC (via powershell, optional) scripts/build-msvc.ps1
#  13. tree coverage gate            scripts/check-tree-coverage.sh
# Any stage failure makes the script exit non-zero. With --keep-going the
# remaining stages still run so that a single report shows every problem.
# remaining stages still run so that a single report shows every problem.
# remaining stages still run so that a single report shows every problem.
# big-endian cross stage (slow: full cross-compile + emulated run) and the MSVC
# big-endian cross stage (slow: full cross-compile + emulated run) and the MSVC
# big-endian cross stage (slow: full cross-compile + emulated run) and the MSVC
# build.  The tree coverage gate runs in every mode: a tree that stopped being
# executed is exactly the regression only that gate can see.
# The tree coverage gate fails on a PARTIAL last record, not only on a GAP.
# Every ctest invocation rewrites LastTest.log, so a single `ctest -R <one test>`
# Every ctest invocation rewrites LastTest.log, so a single `ctest -R <one test>`
# -- the gate's PASS text would then be false while it still exited 0.  Run such
# -- the gate's PASS text would then be false while it still exited 0.  Run such
# one-off invocations in a copy of the tree, or pass --warn-partial to the gate
# explicitly for a deliberate manual partial run.
RUN_TREE_COVERAGE=1
set -uo pipefail
    sed -n '2,25p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
    sed -n '2,25p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
while [ $# -gt 0 ]; do
RUN_TREE_COVERAGE=1
        --no-qemu)    RUN_QEMU=0 ;;
        --no-msvc)    RUN_MSVC=0 ;;
        --quick)      QUICK=1 ;;
        --keep-going) KEEP_GOING=1 ;;
    sed -n '2,25p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
        *) echo "error: unknown argument '$1'" >&2; usage 2 ;;
        --quick)      QUICK=1 ;;
        --keep-going) KEEP_GOING=1 ;;
        -h|--help)    usage 0 ;;
        *) echo "error: unknown argument '$1'" >&2; usage 2 ;;
        --no-qemu)    RUN_QEMU=0 ;;
        --no-msvc)    RUN_MSVC=0 ;;
        --no-tree-coverage) RUN_TREE_COVERAGE=0 ;;
        --no-tree-coverage) RUN_TREE_COVERAGE=0 ;;
        --keep-going) KEEP_GOING=1 ;;
        --keep-going) KEEP_GOING=1 ;;
    printf '\n============================================================\n'
        *) echo "error: unknown argument '$1'" >&2; usage 2 ;;
    printf '== CMD  : %s\n' "$*"
    printf '============================================================\n'
    printf '\n============================================================\n'
    printf '== STAGE: %s\n' "${name}"
        PASSED_STAGES+=("${name}")
    printf '============================================================\n'
        return 0
    local name="$1"
        PASSED_STAGES+=("${name}")
    printf '\n============================================================\n'
    printf '\n============================================================\n'
    printf '== STAGE FAILED: %s (rc=%d)\n' "${name}" "${rc}"
    printf '============================================================\n'
    printf '============================================================\n'
    FAILED_STAGES+=("${name} (rc=${rc})")
    printf '== STAGE FAILED: %s (rc=%d)\n' "${name}" "${rc}"
        printf '== STAGE OK: %s\n' "${name}"
        printf '== STAGE OK: %s\n' "${name}"
        return 0
    summary
    # NB: `local rc=$?` captures the status of the `local` builtin, which is 0,
    # NB: `local rc=$?` captures the status of the `local` builtin, which is 0,
    # so a failing stage was reported as (rc=0).  Capture the status first.
    FAILED_STAGES+=("${name} (rc=${rc})")
    printf '\n============================================================\n'
    printf '== STAGE FAILED: %s (rc=%d)\n' "${name}" "${rc}"
    printf '============================================================\n'
        return 0
    for s in "${PASSED_STAGES[@]+"${PASSED_STAGES[@]}"}"; do
        printf '  PASS  %s\n' "${s}"
    exit "${rc}"
    for s in "${FAILED_STAGES[@]+"${FAILED_STAGES[@]}"}"; do
        printf '  FAIL  %s\n' "${s}"
    printf '\n============================================================\n'
    printf '\n============================================================\n'
    printf '============================================================\n'
    printf '============================================================\n'
    for s in "${PASSED_STAGES[@]+"${PASSED_STAGES[@]}"}"; do
    for s in "${PASSED_STAGES[@]+"${PASSED_STAGES[@]}"}"; do
chmod +x scripts/*.sh 2>/dev/null || true
    for s in "${FAILED_STAGES[@]+"${FAILED_STAGES[@]}"}"; do
# ---------------------------------------------------------------------------
        printf '  FAIL  %s\n' "${s}"
# ---------------------------------------------------------------------------
        "${#PASSED_STAGES[@]}" "${#FAILED_STAGES[@]}"
        "${#PASSED_STAGES[@]}" "${#FAILED_STAGES[@]}"
command -v clang >/dev/null 2>&1 && have_clang=1
command -v aarch64-linux-gnu-gcc >/dev/null 2>&1 && have_cross=1
command -v qemu-x86_64 >/dev/null 2>&1 && have_qemu=1
chmod +x scripts/*.sh 2>/dev/null || true
# ---------------------------------------------------------------------------
# ---------------------------------------------------------------------------
# ---------------------------------------------------------------------------
# ---------------------------------------------------------------------------
have_gcc=0; have_clang=0; have_cross=0; have_qemu=0
    echo "error: aarch64-linux-gnu-gcc not found in PATH" >&2
command -v aarch64-linux-gnu-gcc >/dev/null 2>&1 && have_cross=1
command -v qemu-x86_64 >/dev/null 2>&1 && have_qemu=1
fi
if [ "${have_gcc}" -eq 0 ]; then
# ---------------------------------------------------------------------------
# Build stages
# ---------------------------------------------------------------------------
run_stage "gcc release native"   ./scripts/build-wsl.sh release native
    echo "error: aarch64-linux-gnu-gcc not found in PATH" >&2
    echo "       apt install gcc-aarch64-linux-gnu" >&2
    run_stage "clang release native" ./scripts/build-wsl.sh release native --compiler clang
else
    echo "== skipping clang: not installed"
# ---------------------------------------------------------------------------
# Build stages
# ---------------------------------------------------------------------------
    run_stage "gcc debug native + ASan/UBSan" ./scripts/build-wsl.sh debug native --sanitize
fi
if [ "${have_clang}" -eq 1 ]; then
run_stage "gcc release aarch64" ./scripts/build-wsl.sh release aarch64

# ---------------------------------------------------------------------------
# Shipped-configuration gate (AEAD_BUILD_TESTS=OFF)
# build.  EVERY release build of the library was broken while all 35 ctest targets
# stayed green, because the test configuration is the only one the suite ever builds.
# A test configuration cannot validate a shipped configuration, so the shipped one
# test hooks are off, so `backend` became an unused parameter and -Werror failed the
# build.  EVERY release build of the library was broken while all 35 ctest targets
run_stage "gcc release native (tests OFF)" ./scripts/build-wsl.sh release native --no-tests
# A test configuration cannot validate a shipped configuration, so the shipped one
if [ "${QUICK}" -eq 0 ] && [ "${have_clang}" -eq 1 ]; then
    if clang --target=aarch64-linux-gnu -march=armv8-a+crypto -E - </dev/null >/dev/null 2>&1; then
        echo "== clang aarch64 target available, building the optional clang cross variant"
        CROSS_CLANG_OK=1
if [ "${QUICK}" -eq 0 ] && [ "${have_clang}" -eq 1 ]; then
    if clang --target=aarch64-linux-gnu -march=armv8-a+crypto -E - </dev/null >/dev/null 2>&1; then
        echo "== clang aarch64 target available, building the optional clang cross variant"
        CROSS_CLANG_OK=1
    if [ "${CROSS_CLANG_OK}" -eq 1 ]; then
        echo "== clang cannot target aarch64 here (no sysroot), skipping"
              -DCMAKE_BUILD_TYPE=Release \
              -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-aarch64-clang.cmake \
              -DAEAD_BUILD_TESTS=ON -DAEAD_BUILD_BENCH=ON \
        ( cmake -S . -B build/wsl-release-aarch64-clang -G Ninja \
          && cmake --build build/wsl-release-aarch64-clang --parallel \
          && ctest --test-dir build/wsl-release-aarch64-clang --output-on-failure )
              -DAEAD_BUILD_TESTS=ON -DAEAD_BUILD_BENCH=ON \
            FAILED_STAGES+=("clang release aarch64 (optional)")
          && cmake --build build/wsl-release-aarch64-clang --parallel \
          && ctest --test-dir build/wsl-release-aarch64-clang --output-on-failure )
            PASSED_STAGES+=("clang release aarch64 (optional)")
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
        run_stage "backend gate selftest" ./scripts/backend-gate-selftest.sh
        # Step 3 of the backend verifier is a HARD GATE by default. The library
        # does not call aead_backend_report() yet, so this stage passes an
        # explicit, loudly-banner'd waiver. Remove the flag (and this comment)
        # as soon as the dispatcher reports its backend.
        echo "== NOTE: backend verification runs with --allow-missing-backend-report"
        echo "         because the library has no aead_backend_report() call yet."
        echo "         The default (no flag) is FAIL; see the gate selftest above."
        run_stage "qemu backend verification (waived gate)" \
            ./scripts/qemu-verify-backend.sh --positive-control \
        # Step 3 of the backend verifier is a HARD GATE by default. The library
        # does not call aead_backend_report() yet, so this stage passes an
        echo "== skipping QEMU stages: qemu-x86_64 not installed (apt install qemu-user)"
        # as soon as the dispatcher reports its backend.
        echo "== NOTE: backend verification runs with --allow-missing-backend-report"
        echo "         because the library has no aead_backend_report() call yet."
        echo "         The default (no flag) is FAIL; see the gate selftest above."
        run_stage "qemu backend verification (waived gate)" \
            ./scripts/qemu-verify-backend.sh --positive-control \
# Every other stage targets a little-endian architecture, so this is the only
# place a host-byte-order assumption can be caught. It is a cross build plus an
        echo "== skipping QEMU stages: qemu-x86_64 not installed (apt install qemu-user)"
# SKIPPED and exits 0 when the s390x toolchain is absent, so this stage never
# blocks an environment that cannot build it. --no-qemu also skips it: it needs
# qemu-s390x.
# ---------------------------------------------------------------------------
if [ "${QUICK}" -eq 0 ] && [ "${RUN_QEMU}" -eq 1 ]; then
    run_stage "s390x big-endian" ./scripts/build-s390x-endian.sh --log build/s390x-endian.log
# Every other stage targets a little-endian architecture, so this is the only
    echo "== skipping s390x big-endian stage: $([ "${QUICK}" -eq 1 ] && echo '--quick' || echo '--no-qemu')"
# emulated run, hence it is skipped by --quick. The script itself prints
# SKIPPED and exits 0 when the s390x toolchain is absent, so this stage never
# blocks an environment that cannot build it. --no-qemu also skips it: it needs
# Cross-architecture suite execution (riscv64 / loongarch64 / ppc64le / mips64)
# ---------------------------------------------------------------------------
# a link check. Each tree runs under the emulator its own toolchain declares
    run_stage "s390x big-endian" ./scripts/build-s390x-endian.sh --log build/s390x-endian.log
# if it is missing). A tree that was never configured is skipped with a message
    echo "== skipping s390x big-endian stage: $([ "${QUICK}" -eq 1 ] && echo '--quick' || echo '--no-qemu')"
# ---------------------------------------------------------------------------
# (scripts/qemu-cross-suite.sh reads it from the toolchain file and fails closed
# if it is missing). A tree that was never configured is skipped with a message
# Cross-architecture suite execution (riscv64 / loongarch64 / ppc64le / mips64)
# ---------------------------------------------------------------------------
        elif [ ! -f "${ROOT_DIR}/build-deliver-${_arch}/CMakeCache.txt" ]; then
            echo "== skipping ${_arch} suite: build-deliver-${_arch} not configured"
# path, a word-size assumption or a big-endian byte order bug there cannot fail
# any test, and the "hardware accelerated on every CPU platform" claim rests on
        elif [ ! -f "${ROOT_DIR}/build-deliver-${_arch}/CMakeCache.txt" ]; then
            echo "== skipping ${_arch} suite: build-deliver-${_arch} not configured"
# if it is missing). A tree that was never configured is skipped with a message
# -- its absence is not a regression in this checkout.
# ---------------------------------------------------------------------------
if [ "${QUICK}" -eq 0 ] && [ "${RUN_QEMU}" -eq 1 ]; then
                --build-dir "${ROOT_DIR}/build-deliver-${_arch}" \
    echo "== skipping cross-architecture suites: $([ "${QUICK}" -eq 1 ] && echo '--quick' || echo '--no-qemu')"
            echo "== skipping ${_arch} suite: qemu-${_arch} not installed"
        elif [ ! -f "${ROOT_DIR}/build-deliver-${_arch}/CMakeCache.txt" ]; then
            echo "== skipping ${_arch} suite: build-deliver-${_arch} not configured"
    echo "== skipping cross-architecture suites: $([ "${QUICK}" -eq 1 ] && echo '--quick' || echo '--no-qemu')"
# ---------------------------------------------------------------------------
if [ "${RUN_MSVC}" -eq 1 ] && [ "${QUICK}" -eq 0 ]; then
# ---------------------------------------------------------------------------
    for cand in powershell.exe pwsh.exe /mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe; do
        if command -v "${cand}" >/dev/null 2>&1; then PS_EXE="${cand}"; break; fi
if [ "${RUN_MSVC}" -eq 1 ] && [ "${QUICK}" -eq 0 ]; then
    if [ -n "${PS_EXE}" ] && [ -d /mnt/c ]; then
    for cand in powershell.exe pwsh.exe /mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe; do
    echo "== skipping cross-architecture suites: $([ "${QUICK}" -eq 1 ] && echo '--quick' || echo '--no-qemu')"
            WIN_ROOT="$(wslpath -w "${ROOT_DIR}")"
    if [ -n "${PS_EXE}" ] && [ -d /mnt/c ]; then
            WIN_SCRIPT="$(printf '%s' "${ROOT_DIR}/scripts/build-msvc.ps1" | sed 's#^/mnt/\([a-z]\)/#\1:/#; s#/#\\#g')"
            WIN_ROOT="$(printf '%s' "${ROOT_DIR}" | sed 's#^/mnt/\([a-z]\)/#\1:/#; s#/#\\#g')"
# ---------------------------------------------------------------------------
if [ "${RUN_MSVC}" -eq 1 ] && [ "${QUICK}" -eq 0 ]; then
            WIN_SCRIPT="$(printf '%s' "${ROOT_DIR}/scripts/build-msvc.ps1" | sed 's#^/mnt/\([a-z]\)/#\1:/#; s#/#\\#g')"
    for cand in powershell.exe pwsh.exe /mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe; do
        if command -v "${cand}" >/dev/null 2>&1; then PS_EXE="${cand}"; break; fi
        echo "== skipping MSVC stage: no powershell.exe reachable from WSL"
            "${PS_EXE}" -NoProfile -ExecutionPolicy Bypass \
            -File "${WIN_SCRIPT}" -Root "${WIN_ROOT}" -RunTests
            WIN_SCRIPT="$(wslpath -w "${ROOT_DIR}/scripts/build-msvc.ps1")"
# ---------------------------------------------------------------------------
        else
            WIN_SCRIPT="$(printf '%s' "${ROOT_DIR}/scripts/build-msvc.ps1" | sed 's#^/mnt/\([a-z]\)/#\1:/#; s#/#\\#g')"
            WIN_ROOT="$(printf '%s' "${ROOT_DIR}" | sed 's#^/mnt/\([a-z]\)/#\1:/#; s#/#\\#g')"
# ---------------------------------------------------------------------------
        run_stage "msvc x64 (cl.exe)" \
            "${PS_EXE}" -NoProfile -ExecutionPolicy Bypass \
# Every configured build tree must have been executed.  This runs last so it
# sees the trees the earlier stages just built, and it runs in --quick mode too:
# a tree that silently stops being run is the one regression no other stage sees.
# ---------------------------------------------------------------------------
# ---------------------------------------------------------------------------
    run_stage "tree coverage gate" ./scripts/check-tree-coverage.sh
# ---------------------------------------------------------------------------
# Every configured build tree must have been executed.  This runs last so it
# sees the trees the earlier stages just built, and it runs in --quick mode too:
# a tree that silently stops being run is the one regression no other stage sees.
# it sees the trees the earlier stages just built, and it runs in --quick mode too:
# a tree that silently stops being run is the one regression no other stage sees.
# ---------------------------------------------------------------------------
# It fails when a tree's last record is PARTIAL, because any ctest invocation
# rewrites LastTest.log: one `ctest -R <one test>` destroys the record of the
# full suite, and nothing else in this pipeline re-runs that suite.  A gate that
# full suite, and nothing else in this pipeline re-runs that suite.  A gate that
# ---------------------------------------------------------------------------
# ---------------------------------------------------------------------------
# ---------------------------------------------------------------------------
    run_stage "tree coverage gate" ./scripts/check-tree-coverage.sh
    echo "== skipping tree coverage gate (--no-tree-coverage)"
    echo "== skipping tree coverage gate (--no-tree-coverage)"
fi
# ---------------------------------------------------------------------------
# ---------------------------------------------------------------------------
# ---------------------------------------------------------------------------
summary
# These scripts audit that the documented API matches the headers, that every
# documented command/argument/value is real, and that every public header is
# self-contained.  They read only the checkout (plus build/wsl-release-native for
# target names), so they run after the native build stage and in --quick mode.
# They were previously only ever run by hand: a documented API drift, a
# self-containment regression, or a header/comment mismatch could pass every
# ctest in the tree unnoticed.
# ---------------------------------------------------------------------------
run_stage "documentation/code gates" ./scripts/check-doc-gates.sh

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
