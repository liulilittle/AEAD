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
#  12. cross-arch identity (optional) scripts/cross-arch-identity.sh
#                                      (skipped when an input library is absent)
#  13. every known tree rebuilt from current sources
#                                      scripts/rebuild-known-trees.sh
#  14. tree coverage gate             scripts/check-tree-coverage.sh
#  15. documentation/code consistency  check-doc-gates.sh
#  16. doc snippet compile             check-doc-snippets.sh
#  17-21. SP4 cross-compile smoke      s390x / riscv64 / mips64 / loongarch64
#                                      / ppc64le (cross build only; skipped
#                                      when the matching toolchain is absent)
#  22. s390x CPACF encoding gate       scripts/check-s390x-cpacf-encoding.sh
#                                      (skipped when no s390x object exists)
#  23. MIPS64 MSA gate                 scripts/check-mips64-msa-gate.sh
#                                      (two CPU models: MSA present and MSA
#                                      absent; skipped without qemu-mips64)
#  24. SP4 ISA mnemonics               scripts/check-sp4-isa-mnemonics.sh
#                                      (riscv64/mips64/loongarch64/ppc64le
#                                      objects must still contain their ISA
#                                      instructions; skipped per-arch when
#                                      that object or objdump is absent)
#  25. ISA flag propagation            scripts/verify-isa-flags.sh
#                                      (per-file ISA switches must reach the
#                                      compiler; without this a lost -mlsx /
#                                      -mmsa / -mcpu silently degrades every
#                                      kernel to the portable fallback and
#                                      the behaviour tests stay green)
#  26. ISA claim verification          scripts/verify-isa-claims.sh
#                                      (src/x86: a file whose name advertises
#                                      an ISA extension must implement it, or
#                                      be explicitly exempted)
#  27. comment symbol resolution        scripts/check-comment-symbols.py
#                                      (a comment naming aead_xxx() or
#                                      aead_xxx_* must name something the
#                                      tree declares; bare identifiers and
#                                      historical/proposed mentions are out
#                                      of scope)
#  28. shipped-flag digest compile      scripts/digest-ship-check.sh
#                                      (digest TUs must compile clean with
#                                      AEAD_BUILD_TESTS=OFF flags; the test
#                                      build can hide a diagnostic that only
#                                      appears without AEAD_TESTING)
#  29. C++ header matrix                scripts/check-cxx-matrix.sh
#                                      (aead.hpp across 4 standards x 2
#                                      compilers plus no-exceptions/
#                                      no-rtti/throw combinations)
#  30. thread safety (TSan)             scripts/thread-safety.sh
#                                      (skipped by --quick: 35 s)
#  31. AEAD/mode mutation red-proofs    scripts/aead-mutation.sh
#                                      (each mutation edits one expression,
#                                      asserts the test FAILS, restores, and
#                                      asserts it PASSES again -- this is the
#                                      mechanical form of the "break the
#                                      implementation, the test must go red"
#                                      rule.  A mutation that changes nothing
#                                      is reported as SETUP-FAILED and fails
#                                      the stage, so a toothless test cannot
#                                      hide behind a no-op edit.
#                                      Skipped by --quick: 70 s)
#  32. digest mutation red-proofs       scripts/digest-mutation.sh
#                                      (10 mutations, each declaring the
#                                      backend TIER that contains the kernel
#                                      it breaks.  That tier is forced for the
#                                      run, because a soft-forced KAT cannot
#                                      see a broken src/x86/sha256_shani.c --
#                                      measured: soft rc=0 while shani rc=1
#                                      on the same corruption.  Retargeting a
#                                      shani mutation to the soft tier makes
#                                      this stage report NOT DETECTED, which
#                                      is how the tier argument is kept
#                                      honest rather than decorative.)
#  33. skip recording                  scripts/check-skip-recording.py
#                                      (every gate that suppresses a stage
#                                      must call skip_stage, not just print;
#                                      measured: the ASan/UBSan stage was
#                                      silently absent under --quick while the
#                                      summary still said failed: 0)
#
# Any stage failure makes the script exit non-zero. With --keep-going the
# remaining stages still run so that a single report shows every problem.
#
# --quick skips the sanitizer, the clang aarch64 cross build, the s390x
# big-endian cross stage (slow: full cross-compile + emulated run) and the MSVC
# build.  Stages 12 and 13 run in --quick too: a tree that was not rebuilt, or
# whose last record does not match its registered tests, is exactly the class of
# regression the fast path is most likely to hide.
#
set -uo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

RUN_QEMU=1
RUN_MSVC=1
QUICK=0
KEEP_GOING=0

usage() {
    sed -n '2,34p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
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
SKIPPED_STAGES=()

# skip_stage <name> <reason>
#
# A skipped stage must be recorded, not just announced.  Without this the
# summary of a --quick run looks identical to a full run that passed every
# stage: both print "failed: 0" and neither says which guarantees were never
# checked.  That is the failure mode where a green build means "the heavy
# gates did not run", which is worse than a red one.
skip_stage() {
    local name="$1" reason="$2"
    SKIPPED_STAGES+=("${name} (${reason})")
    printf '\n============================================================\n'
    printf '== STAGE SKIPPED: %s (%s)\n' "${name}" "${reason}"
    printf '============================================================\n'
}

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
    for s in "${SKIPPED_STAGES[@]+"${SKIPPED_STAGES[@]}"}"; do
        printf '  SKIP  %s\n' "${s}"
    done
    printf '  passed: %d  failed: %d  skipped: %d\n' \
        "${#PASSED_STAGES[@]}" "${#FAILED_STAGES[@]}" "${#SKIPPED_STAGES[@]}"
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
    skip_stage "clang release native" "clang not installed"
fi

if [ "${QUICK}" -eq 0 ]; then
    run_stage "gcc debug native + ASan/UBSan" ./scripts/build-wsl.sh debug native --sanitize
else
    skip_stage "gcc debug native + ASan/UBSan" "--quick"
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

# ---------------------------------------------------------------------------
# Constant-time claims at -O0
#
# The release builds above run test_constant_time at -O3, where both compilers
# vectorise aead_ct_memcmp to under one measured cycle per call: every case
# correctly reports SKIPPED (per-call cost below the 25-cycle timer resolution),
# so no constant-time claim is actually asserted there -- the green result only
# proves the negative control still works.  A debug (-O0) build makes those calls
# ~176 and ~60 cycles, so all four cases measure and assert.  This stage runs
# that build and fails if any case is skipped, because a skipped case would mean
# the gate is not checking anything.
# ---------------------------------------------------------------------------
run_stage "constant-time claims (-O0)" ./scripts/constant-time-o0-gate.sh

if [ "${QUICK}" -eq 0 ] && [ "${have_clang}" -eq 1 ]; then
    if clang --target=aarch64-linux-gnu -march=armv8-a+crypto -E - </dev/null >/dev/null 2>&1; then
        echo "== clang aarch64 target available, building the optional clang cross variant"
        CROSS_CLANG_OK=1
    else
        skip_stage "clang release aarch64" "no aarch64 sysroot"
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
else
    # Either --quick or clang is absent.  Both mean the optional clang
    # aarch64 cross build does not run, and the summary has to say so.
    skip_stage "clang release aarch64 (optional)" \
        "$([ "${QUICK}" -eq 1 ] && echo '--quick' || echo 'clang not installed')"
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
        skip_stage "QEMU stages" "qemu-x86_64 not installed"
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
    # Cheap wiring check, not a run: verify-s390x-gate.sh is the negative
    # control for this gate (mutate aead_load_be32, assert the gate fails)
    # but re-runs the whole gate three times (~786 s measured: one --quick
    # run is 262 s), so it is a manual step, not a stage. This stage only
    # asserts the gate and its control both exist and are mutually
    # referenced, so deleting either does not go unnoticed.
    run_stage "s390x gate wiring" ./scripts/check-s390x-gate-wiring.sh
else
    skip_stage "s390x big-endian" "$([ "${QUICK}" -eq 1 ] && echo '--quick' || echo '--no-qemu')"
fi

# ---------------------------------------------------------------------------
# SP4 cross-compile smoke (s390x / riscv64 / mips64 / loongarch64)
#
# Cross-build only (no execution: the host is x86_64). These stages validate
# that each new-ISA backend translation unit compiles under its target toolchain
# with AEAD_STRICT_WARNINGS=ON.  When a toolchain is absent the stage prints
# SKIPPED and exits 0, so an environment that cannot build it is never blocked.
# ---------------------------------------------------------------------------
run_smoke() {
    local name="$1"; local cc="$2"; local bdir="$3"
    if command -v "${cc}" >/dev/null 2>&1; then
        run_stage "${name}" ./scripts/build-wsl.sh release "${bdir}"
    else
        skip_stage "${name}" "${cc} not installed"
    fi
}

run_smoke "cross s390x"     s390x-linux-gnu-gcc     s390x
run_smoke "cross riscv64"   riscv64-linux-gnu-gcc   riscv64
run_smoke "cross mips64"    mips64-linux-gnuabi64-gcc mips64
run_smoke "cross loongarch64" loongarch64-linux-gnu-gcc loongarch64
run_smoke "cross ppc64le"   powerpc64le-linux-gnu-gcc ppc64le

# The s390x CPACF kernels carry hand-written inline assembly, so the object
# code is the only place their architectural encoding can be checked without
# a z-series machine.  The script exits 0 with SKIP when no s390x object was
# produced, so hosts without the cross toolchain are not blocked.
if [ -f build/sp4-s390x/CMakeFiles/aead.dir/src/sp4/s390x.c.o ]; then
    run_stage "s390x CPACF encoding" ./scripts/check-s390x-cpacf-encoding.sh
fi

# The MIPS64 table publishes MSA AES kernels behind a result-checking runtime
# probe.  A qemu CPU model without MSA ignores the encoding silently, so the
# only evidence that the probe decides correctly is the KAT outcome under both
# a model that executes MSA (Loongson-3A4000) and one that does not
# (MIPS64R2-generic).  The script exits 0 with SKIPPED when the binary or the
# emulator is absent, so hosts without the MIPS64 cross toolchain are not
# blocked.
if [ "${RUN_QEMU}" -eq 1 ]; then
    run_stage "mips64 MSA gate" ./scripts/check-mips64-msa-gate.sh \
        --log build/mips64-msa-gate.log
else
    skip_stage "mips64 MSA gate" "--no-qemu"
fi

# Execution coverage for the mips64 cross tree: build-all's mips64 stage only
# cross-compiles (build-wsl.sh release mips64) and never runs a single test.
# build/mips64-check is a persistent tree in rebuild-known-trees.sh, so the
# suite it holds is present whenever the tree is. This runs those tests under
# qemu-mips64 (70 tests, excluding the ~426 s SLH-DSA parameter sweep) and is
# measured at 97-114 s. It is SKIPPED without the emulator, since the suite
# exits 3 (fail-closed) when the build declares no working emulator.
if [ "${RUN_QEMU}" -eq 1 ] && command -v qemu-mips64 >/dev/null 2>&1; then
    run_stage "mips64 cross suite (qemu)" \
        ./scripts/qemu-cross-suite.sh --build-dir build/mips64-check \
        --exclude pq_slhdsa
else
    skip_stage "mips64 cross suite (qemu)" "no qemu-mips64 or --no-qemu"
fi

# Behaviour gates cannot see a backend that lost its ISA instructions: every
# SP4 backend falls back to portable when its probe says the extension is
# absent, so the KAT stays green while the hardware path is gone.  This stage
# asserts the objects still contain the instructions.  It skips per-arch when
# the object was not built, so hosts without a given cross toolchain are not
# blocked.
run_stage "sp4 ISA mnemonics" ./scripts/check-sp4-isa-mnemonics.sh

# The per-file ISA flags (-mlsx / -mmsa / -mcpu=power8 -maltivec -mvsx) are what
# make the compiler emit vector instructions at all.  If one is dropped the
# backend still compiles and every KAT still passes -- it just runs the portable
# path forever.  Neither the mnemonics stage above nor any behaviour test can
# see that, so the flags themselves are asserted here.
run_stage "ISA flag propagation" ./scripts/verify-isa-flags.sh
# A file named after an ISA extension must implement that extension, or carry
# an explicit exemption.  Scoped to src/x86; recorded here because it was an
# independent gate that nothing ran -- its regression was unguarded.
run_stage "ISA claim verification" ./scripts/verify-isa-claims.sh

# tests/oracle/verify_kats ships as a committed binary and is the only thing
# that checks the RFC KAT headers against an OpenSSL oracle.  Round 808 found
# it 243 rows stale: a source change added check_camellia() but the binary was
# never rebuilt, so the shipped executable silently verified the pre-camellia
# set.  This rebuilds from the current source and compares row totals with the
# headers, so both the binary and the source have to agree with the data.
run_stage "KAT oracle sync" ./scripts/check-kat-binary-sync.py

# Static counterpart to the stage above, and the one that names the defect:
# every kat_*.h must be #included by verify_kats.c AND have its *_COUNT macro
# drive a for-loop.  The runtime row accounting cannot tell "loop truncated"
# from "header never included" -- it only sees a different total -- while this
# gate prints the header and the macro.  It had no wire at all before round 809.
run_stage "KAT header coverage" bash tests/oracle/check_kat_coverage.sh

# A comment that names a function in call form, or a symbol family with the
# `_*` wildcard, must name something the tree actually declares.  Two such
# claims were fiction in this tree: aead_ccp.c described its Poly1305 bulk path
# as calling `aead_poly1305_blocks_*` (never existed; the real entry point is
# aead_poly1305_absorb_ifma) and bn_internal.h listed `aead_bn_sub_n()` among
# its branch-free helpers (the real name is aead_bn_sub).  A reader following
# either comment would look for code that is not there.
run_stage "comment symbol resolution" ./scripts/check-comment-symbols.py

# The shipped configuration defines neither AEAD_TESTING nor the test harness
# include.  A digest TU can therefore warn only there -- an unused helper that
# a test binary keeps alive, for instance -- and every test target would still
# build clean.  This compiles each digest TU with the shipped flag set.
run_stage "shipped-flag digest compile" ./scripts/digest-ship-check.sh

# aead.hpp is compiled in four language standards by two compilers, with and
# without exceptions/RTTI.  A header that only works under the default flags
# breaks downstream consumers, and no C test target sees it.
run_stage "C++ header matrix" ./scripts/check-cxx-matrix.sh

# ThreadSanitizer with halt_on_error=1.  A race report alone leaves the process
# exiting 0, so a gate that greps its own log would pass while racing; this one
# asserts the exit status.  Also asserts the library really carries __tsan
# symbols -- a clean run against an uninstrumented library proves nothing.
if [ "${QUICK}" -eq 0 ]; then
    run_stage "thread safety (TSan)" ./scripts/thread-safety.sh
else
    skip_stage "thread safety (TSan)" "--quick"
fi

# The rule "break the implementation, the test must go red" is only a practice
# until something executes it.  Each mutation below edits one expression in one
# source file, asserts the affected test FAILS, restores the file, and asserts
# the same binary PASSES again.  A no-op mutation is reported as SETUP-FAILED
# and fails the stage, which is what a toothless test looks like from here.
if [ "${QUICK}" -eq 0 ]; then
    run_stage "AEAD/mode mutation red-proofs" ./scripts/aead-mutation.sh
else
    skip_stage "AEAD/mode mutation red-proofs" "--quick"
fi

# Same idea for the digest layer, with one addition: each mutation names the
# backend tier that actually contains the kernel it breaks, and the KAT is run
# with that tier forced.  Pinning every run to the soft tier is what made the
# accelerated kernels unprovable in an earlier revision of this script.
if [ "${QUICK}" -eq 0 ]; then
    run_stage "digest mutation red-proofs" ./scripts/digest-mutation.sh
else
    skip_stage "digest mutation red-proofs" "--quick"
fi

# A gate that suppresses a stage must record it.  This is checked statically,
# because the failure mode is invisible at run time: the suppressed stage
# simply never appears, and a summary that only counts passed/failed still
# reports a clean run over fewer guarantees.  Measured before this gate: the
# ASan/UBSan stage vanished under --quick and the summary said `failed: 0`.
run_stage "skip recording" ./scripts/check-skip-recording.py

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
        skip_stage "msvc x64 (cl.exe)" "no powershell.exe reachable from WSL"
    fi
fi

# ---------------------------------------------------------------------------
# Cross-architecture identity.
#
# Independent of the MSVC stage above: its x86/a64/a32 comparisons only need the
# three static libraries, and the MSVC step is skipped by cross-arch-identity.sh
# itself when build/msvc-x64/aead.lib is absent.  The shipped (tests-OFF) tree and
# the arm32 check tree are NOT produced by any other stage in this script, so a
# missing input means SKIP rather than FAIL -- otherwise a run whose purpose was
# only the native/gcc/ASan suite would be broken by an unrelated absent tree.
# ---------------------------------------------------------------------------
if [ -f "${ROOT_DIR}/build/wsl-release-native-shipped/libaead.a" ] && \
   [ -f "${ROOT_DIR}/build/wsl-release-aarch64/libaead.a" ] && \
   [ -f "${ROOT_DIR}/build/arm32/libaead.a" ]; then
    run_stage "cross-arch identity (x86/a64/a32/msvc)" \
        ./scripts/cross-arch-identity.sh --log build/cross-arch-identity.log
else
    skip_stage "cross-arch identity" "an input library is missing"
    echo "   (expected build/wsl-release-native-shipped, build/wsl-release-aarch64,"
    echo "    build/arm32 -- built by scripts/build-wsl.sh)"
fi

# ---------------------------------------------------------------------------
# Result
# ---------------------------------------------------------------------------
summary
if [ "${#FAILED_STAGES[@]}" -ne 0 ]; then
    printf '\nRESULT: FAIL\n'
    exit 1
fi

# ---------------------------------------------------------------------------
# Every known tree rebuilt from the current sources
#
# The stages above only ever configure a handful of trees.  Every other tree on
# disk -- cross-architecture checks, per-round scratch builds, historical
# configuration experiments -- keeps whatever it was configured with, so its
# libaead.a silently ages while the sources move on.  Its LastTest.log then
# describes an older revision and, worse, a newly registered test can have no
# executable at all: ctest reports "Not Run" while the coverage gate still sees
# a non-empty log (round 549).  Rebuilding every registered tree makes the
# tree-coverage gate below mean what it says.
# ---------------------------------------------------------------------------
run_stage "rebuild every known tree" ./scripts/rebuild-known-trees.sh

# ---------------------------------------------------------------------------
# Tree coverage gate
#
# Last, because it reads the evidence every earlier stage produced.  It fails
# when a test-bearing tree has no run, a partial run, a run of a different test
# set, or a libaead.a older than the sources.
# ---------------------------------------------------------------------------
run_stage "tree coverage gate" ./scripts/check-tree-coverage.sh

# ---------------------------------------------------------------------------
# Documentation/code consistency
#
# These two had no CI wire.
# ---------------------------------------------------------------------------
run_stage "documentation/code gates" ./scripts/check-doc-gates.sh

# The snippet gate needs the native lib; pass its build directory explicitly.
run_stage "doc snippet compile" ./scripts/check-doc-snippets.sh \
    --build-dir "${ROOT_DIR}/build/wsl-release-native"

summary
if [ "${#FAILED_STAGES[@]}" -ne 0 ]; then
    printf '\nRESULT: FAIL\n'
    exit 1
fi
printf '\nRESULT: PASS\n'
exit 0
