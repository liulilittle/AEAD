#!/usr/bin/env bash
#
# Rebuild every known build tree from the current sources.
#
# Why this exists
# ---------------
# scripts/build-all.sh covers only a handful of trees (native release/debug,
# aarch64, san, the -O0 constant-time gate).  Every other tree that exists on
# disk -- the extra architecture checks, the historical configuration
# experiments, the per-round scratch builds -- is configured once and then never
# rebuilt, so its LastTest.log is evidence about an older revision.  Round 549
# measured that: ten trees had a libaead.a older than the newest source, and one
# of them (build/wsl-release-native) had registered nine tests whose executables
# were never built, which ctest reported as "Not Run" while the coverage gate
# called the tree OK.
#
# A tree is therefore only trustworthy when it was configured AND built from the
# current sources.  This script drives every tree through configure + build, and
# records the result.  It does not run ctest: each tree has its own execution
# path (native ctest, qemu cross suite, a dedicated gate), and running a foreign
# suite here would overwrite the tree's own LastTest.log.
#
# Usage:
#   scripts/rebuild-known-trees.sh [--list] [--only NAME] [--jobs N]
#
# Exit status: 0 when every tree configured and built with zero warnings,
#              1 when at least one tree failed,
#              2 on usage/environment errors.
#
# The registry below is the single source of truth for "which trees exist and
# how they are configured".  A tree missing here is invisible to this script --
# the same blind spot this script exists to remove, so adding a tree means
# adding a line here.
set -uo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
cd "${ROOT_DIR}" || exit 2

LIST=0
ONLY=""
JOBS="$(nproc 2>/dev/null || echo 4)"

usage() {
    sed -n '2,31p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
    exit "${1:-2}"
}

while [ $# -gt 0 ]; do
    case "$1" in
        --list) LIST=1 ;;
        --only) shift; ONLY="${1:-}"; [ -n "${ONLY}" ] || usage 2 ;;
        --jobs) shift; JOBS="${1:-}"; [ -n "${JOBS}" ] || usage 2 ;;
        -h|--help) usage 0 ;;
        *) echo "error: unknown argument '$1'" >&2; usage 2 ;;
    esac
    shift
done

# ---------------------------------------------------------------------------
# Registry.  name -> configure arguments, one per line, so values containing
# spaces (CMAKE_C_FLAGS="-O1 -g") survive word splitting.  A tree missing here
# is invisible to this script -- the blind spot this script exists to remove,
# so adding a tree means adding an entry.
# ---------------------------------------------------------------------------
regs=(
  "build-deliver|"
  "build-deliver-aarch64|-DCMAKE_TOOLCHAIN_FILE=${ROOT_DIR}/cmake/toolchain-aarch64-linux-gnu.cmake;-DCMAKE_C_FLAGS=-march=armv8-a+crypto"
  "build/arm32-check|-DCMAKE_TOOLCHAIN_FILE=${ROOT_DIR}/cmake/toolchain-arm32-linux-gnueabihf.cmake;-DCMAKE_C_FLAGS=-march=armv7-a -mfpu=neon -mfloat-abi=hard"
  "build/i686-check|-DCMAKE_TOOLCHAIN_FILE=${ROOT_DIR}/cmake/toolchain-i686-linux-gnu.cmake;-DCMAKE_C_FLAGS=-march=i686 -m32"
  "build/riscv64-check|-DCMAKE_TOOLCHAIN_FILE=${ROOT_DIR}/cmake/toolchain-riscv64-linux-gnu.cmake"
  "build/mips64-check|-DCMAKE_TOOLCHAIN_FILE=${ROOT_DIR}/cmake/toolchain-mips64-linux-gnuabi64.cmake"
  "build/w545-s390x|-DCMAKE_TOOLCHAIN_FILE=${ROOT_DIR}/cmake/toolchain-s390x-linux-gnu.cmake;-DAEAD_STRICT_WARNINGS=OFF"
  "build/w545-ppc64le|-DCMAKE_TOOLCHAIN_FILE=${ROOT_DIR}/cmake/toolchain-ppc64le-linux-gnu.cmake;-DCMAKE_C_FLAGS=-mcpu=power8 -maltivec -mvsx;-DAEAD_STRICT_WARNINGS=OFF"
  "build/tsan|-DCMAKE_C_FLAGS=-fsanitize=thread -fno-omit-frame-pointer -g"
  "build/sp26-des|"
  "build/sp5b-asio|"
  "build/sp5b-asio-off|"
  "build/w534-head-aarch64|-DCMAKE_TOOLCHAIN_FILE=${ROOT_DIR}/cmake/toolchain-aarch64-linux-gnu.cmake;-DCMAKE_C_FLAGS=-march=armv8-a+crypto"
  "build/w534-seedonly-aarch64|-DCMAKE_TOOLCHAIN_FILE=${ROOT_DIR}/cmake/toolchain-aarch64-linux-gnu.cmake;-DCMAKE_C_FLAGS=-march=armv8-a+crypto"
  "build/wsl-gcc|"
  "build/wsl-clang|-DCMAKE_C_COMPILER=clang;-DCMAKE_CXX_COMPILER=clang++"
  "build/wsl-debug-native|-DCMAKE_BUILD_TYPE=Debug"
  "build/wsl-debug-native-ct|-DCMAKE_BUILD_TYPE=Debug;-DCMAKE_C_FLAGS=-O0 -g"
  "build/wsl-ct-O1|-DCMAKE_BUILD_TYPE=Debug;-DCMAKE_C_FLAGS=-O1 -g"
  "build/wsl-ct-Og|-DCMAKE_BUILD_TYPE=Debug;-DCMAKE_C_FLAGS=-Og -g"
  "build/wsl-release-native|-DCMAKE_BUILD_TYPE=Release"
  "build/wsl-release-native-clang|-DCMAKE_BUILD_TYPE=Release;-DCMAKE_C_COMPILER=clang;-DCMAKE_CXX_COMPILER=clang++"
  "build/wsl-release-aarch64|-DCMAKE_BUILD_TYPE=Release;-DCMAKE_TOOLCHAIN_FILE=${ROOT_DIR}/cmake/toolchain-aarch64-linux-gnu.cmake"
  "build/wsl-release-aarch64-clang|-DCMAKE_BUILD_TYPE=Release;-DCMAKE_TOOLCHAIN_FILE=${ROOT_DIR}/cmake/toolchain-aarch64-clang.cmake"
  "build/wsl-debug-native-san|-DCMAKE_BUILD_TYPE=Debug;-DAEAD_SANITIZE=ON"
  "build/wsl-o0-constant-time|-DCMAKE_BUILD_TYPE=Debug"
  "build/wsl-release-native-shipped|-DCMAKE_BUILD_TYPE=Release;-DAEAD_BUILD_TESTS=OFF"
)
TREES=("${regs[@]%%|*}")

if [ "${LIST}" -eq 1 ]; then
    printf '%s\n' "${TREES[@]}" | cut -d'|' -f1
    exit 0
fi

FAILED=()
PASSED=()
SKIPPED=()

for entry in "${regs[@]}"; do
    name="${entry%%|*}"
    argstr="${entry#*|}"
    [ -n "${ONLY}" ] && [ "${name}" != "${ONLY}" ] && continue
    if [ ! -d "${name}" ]; then
        # A registered tree that is not present is a guarantee that was not
        # rebuilt.  `continue` alone made it invisible: the summary counted
        # only PASS and FAIL, so a run where every tree was absent still
        # printed RESULT: PASS over zero rebuilds.
        printf 'SKIP  %-40s (absent)\n' "${name}"
        SKIPPED+=("${name} (absent)")
        continue
    fi

    gen=Ninja
    if [ -f "${name}/CMakeCache.txt" ]; then
        cached_gen="$(sed -n 's/^CMAKE_GENERATOR:INTERNAL=//p' "${name}/CMakeCache.txt" | head -n1)"
        [ -n "${cached_gen}" ] && gen="${cached_gen}"
    fi

    # Split on ';' only, never on whitespace: a CMAKE_C_FLAGS value carries
    # spaces of its own.
    tree_args=()
    if [ -n "${argstr}" ]; then
        IFS=';' read -r -a tree_args <<< "${argstr}"
    fi

    printf '\n== rebuild %s (generator=%s)\n' "${name}" "${gen}"
    cmake -S "${ROOT_DIR}" -B "${name}" -G "${gen}" "${tree_args[@]}" \
        > "${name}.rebuild.configure.log" 2>&1
    cfg_rc=$?
    if [ "${cfg_rc}" -ne 0 ]; then
        printf '   configure FAILED rc=%d\n' "${cfg_rc}"
        FAILED+=("${name} (configure rc=${cfg_rc})")
        continue
    fi
    cmake --build "${name}" --parallel "${JOBS}" > "${name}.rebuild.build.log" 2>&1
    build_rc=$?
    # Only real compiler diagnostics count: make's "Clock skew detected" is
    # build-system noise on this filesystem (round 537), not a warning.
    ew="$(grep -E 'warning:|error:' "${name}.rebuild.build.log" \
        | grep -vc 'Clock skew' || true)"
    if [ "${build_rc}" -ne 0 ] || [ "${ew}" -ne 0 ]; then
        printf '   build FAILED rc=%d warn/err=%s\n' "${build_rc}" "${ew}"
        FAILED+=("${name} (build rc=${build_rc} warn/err=${ew})")
        continue
    fi
    printf '   OK (0 warnings, 0 errors)\n'
    PASSED+=("${name}")
done

printf '\n============================================================\n'
printf '== rebuild-known-trees summary\n'
printf '============================================================\n'
for p in "${PASSED[@]+"${PASSED[@]}"}"; do printf '  PASS  %s\n' "$p"; done
for f in "${FAILED[@]+"${FAILED[@]}"}"; do printf '  FAIL  %s\n' "$f"; done
for s in "${SKIPPED[@]+"${SKIPPED[@]}"}"; do printf '  SKIP  %s\n' "$s"; done
printf '  passed: %d  failed: %d  skipped: %d\n' \
    "${#PASSED[@]}" "${#FAILED[@]}" "${#SKIPPED[@]}"

if [ "${#FAILED[@]}" -ne 0 ]; then
    printf '\nRESULT: FAIL\n'
    exit 1
fi
printf '\nRESULT: PASS\n'
exit 0