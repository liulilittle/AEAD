#!/usr/bin/env bash
#
# Verify that the per-file ISA flags in CMakeLists.txt are actually applied.
#
# The check works on a throw-away copy of the source tree: dummy translation
# units whose names follow the documented conventions are added under
# src/x86/ and src/arm/, the project is configured for x86-64 and for aarch64,
# and the resulting per-file compile flags are printed and asserted. Nothing in
# the real working tree is modified.
#
# Usage:
#   scripts/verify-isa-flags.sh [--work <dir>] [--verbose]
#
# Exit status: 0 when every expectation holds, 1 otherwise.
#
set -uo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

WORK="${ROOT_DIR}/build/verify-isa-flags"
VERBOSE=0

















































find "${WORK}/src" -name '*.c' -delete
mkdir -p "${WORK}/src/x86" "${WORK}/src/arm"

DUMMIES=(
    "src/x86/aesni_probe.c"
    "src/x86/ghash_pclmul.c"
    "src/x86/ctr_avx2.c"
    "src/x86/gcm_vaes.c"
    "src/x86/gcm_avx512.c"
    "src/x86/ghash_gfni.c"
    "src/x86/sha_shani.c"
    "src/arm/aes_ce.c"
    "src/arm/ghash_neon.c"
)
i=0
for f in "${DUMMIES[@]}"; do
    i=$((i + 1))
    {
        printf 'void aead_isa_probe_%d(void);\n' "${i}"
        printf 'void aead_isa_probe_%d(void) {}\n' "${i}"
    } > "${WORK}/${f}"
done

flags_for() {
    local build="$1" pattern="$2"
    python3 - "${build}" "${pattern}" <<'PY'
import re, subprocess, sys
build, pattern = sys.argv[1], sys.argv[2]
out = subprocess.run(['ninja', '-C', build, '-t', 'commands'],
                     capture_output=True, text=True).stdout






    "src/arm/sve2_kernels.c"
)
i=0
for f in "${DUMMIES[@]}"; do
    i=$((i + 1))
    {
        printf 'void aead_isa_probe_%d(void);\n' "${i}"
        printf 'void aead_isa_probe_%d(void) {}\n' "${i}"
    } > "${WORK}/${f}"
done

flags_for() {
    local build="$1" pattern="$2"
    python3 - "${build}" "${pattern}" <<'PY'
import re, subprocess, sys
build, pattern = sys.argv[1], sys.argv[2]
out = subprocess.run(['ninja', '-C', build, '-t', 'commands'],
                     capture_output=True, text=True).stdout
found = {}
for line in out.splitlines():
    m = re.search(r' -c (\S+\.c)$', line)
    if not m or pattern not in m.group(1):
        continue
    if 'aead_shared.dir' in line and 'aead.dir' in line:
        continue
    flags = re.findall(r'(-m[a-z0-9][a-z0-9.]*)', line)
    found[m.group(1)] = ' '.join(flags) if flags else '(none)'
for src in sorted(found):
    print(f'{src}\t{found[src]}')
PY
}





























# The x86 expectations below are per compiler where the branch is: clang gets
# -fno-inline-functions on the wide GHASH/GCM kernels, GNU gets -fschedule-insns
# on the SHA-512 round.  Read the id from the throw-away configure, never
# assume the host compiler.
compiler_id() {
    local f
    f=$(ls "${WORK}"/build-x86/CMakeFiles/*/CMakeCCompiler.cmake 2>/dev/null | head -1)
    [ -n "${f}" ] || { echo unknown; return; }
    sed -n 's/^set(CMAKE_C_COMPILER_ID "\(.*\)")$/\1/p' "${f}" | head -1
}

# ---------------------------------------------------------------------------
# x86-64
# ---------------------------------------------------------------------------
echo
echo "== x86-64 (native)"
cmake -S "${WORK}" -B "${WORK}/build-x86" -G Ninja \
      -DCMAKE_BUILD_TYPE=Release -DAEAD_BUILD_SHARED=ON -DAEAD_BUILD_TESTS=OFF \
      > "${WORK}/configure-x86.log" 2>&1
cfg_rc=$?
echo "  configure rc=${cfg_rc}"
[ "${cfg_rc}" -eq 0 ] || { echo "configure failed:"; tail -20 "${WORK}/configure-x86.log"; exit 1; }

while IFS=$'\t' read -r src flags; do
    base="$(basename "${src}")"
    [ "${VERBOSE}" -eq 1 ] && printf '  flags %-20s %s\n' "${base}" "${flags}"
    case "${base}" in
        aesni_probe.c)   check "${base}" "-maes -msse4.1" "${flags}" ;;
        ghash_pclmul.c)  check "${base}" "-mpclmul -msse4.1 -maes" "${flags}" ;;
        ctr_avx2.c)      check "${base}" "-mavx2 -maes -mpclmul" "${flags}" ;;
        gcm_vaes.c)      check "${base}" "-mavx2 -mvaes -mpclmul -maes" "${flags}" ;;
        gcm_avx512.c)    check "${base}" "-mavx512f -mavx512vl -mavx512bw -mvaes -mvpclmulqdq -maes -mpclmul" "${flags}" ;;
        ghash_gfni.c)    check "${base}" "-mgfni -mavx2 -msse4.1" "${flags}" ;;
        sha_shani.c)     check "${base}" "-msha -mssse3 -msse4.1" "${flags}" ;;
    esac
done < <(flags_for "${WORK}/build-x86" "src/x86")

echo "  building..."
cmake --build "${WORK}/build-x86" --parallel > "${WORK}/build-x86.log" 2>&1
x86_build_rc=$?
























    echo "  OK    libaead.a produced" || { echo "  FAIL  libaead.a missing"; FAILURES=$((FAILURES + 1)); }
ls "${WORK}/build-x86/libaead_shared.so" >/dev/null 2>&1 &&
    echo "  OK    libaead_shared.so produced (AEAD_BUILD_SHARED=ON)" ||
    { echo "  FAIL  libaead_shared.so missing"; FAILURES=$((FAILURES + 1)); }

# ---------------------------------------------------------------------------
# aarch64
# ---------------------------------------------------------------------------
echo
echo "== aarch64 (cross)"
cmake -S "${WORK}" -B "${WORK}/build-arm" -G Ninja \
      -DCMAKE_BUILD_TYPE=Release -DAEAD_BUILD_TESTS=OFF \
      -DCMAKE_TOOLCHAIN_FILE="${ROOT_DIR}/cmake/toolchain-aarch64-linux-gnu.cmake" \
      > "${WORK}/configure-arm.log" 2>&1
cfg_rc=$?
echo "  configure rc=${cfg_rc}"
[ "${cfg_rc}" -eq 0 ] || { echo "configure failed:"; tail -20 "${WORK}/configure-arm.log"; exit 1; }

while IFS=$'\t' read -r src flags; do
    base="$(basename "${src}")"
    [ "${VERBOSE}" -eq 1 ] && printf '  flags %-20s %s\n' "${base}" "${flags}"
    contains "${base}" "-march" "${flags}"
done < <(flags_for "${WORK}/build-arm" "src/arm")

echo "  building..."
cmake --build "${WORK}/build-arm" --parallel > "${WORK}/build-arm.log" 2>&1
build_rc=$?
echo "  build rc=${build_rc}"
[ "${build_rc}" -eq 0 ] || { tail -20 "${WORK}/build-arm.log"; FAILURES=$((FAILURES + 1)); }

# x86 sources must NOT be compiled in the ARM build.
arm_sources=$(grep -E 'aead: [0-9]+ source' "${WORK}/configure-arm.log" || true)
echo "  ${arm_sources#-- }"

# ---------------------------------------------------------------------------
# Empty src/ must not break configuration
# ---------------------------------------------------------------------------
echo
echo "== empty src/ (fallback placeholder)"
EMPTY="${WORK}/empty"









































































































































































































































# Empty src/ must not break configuration
# ---------------------------------------------------------------------------
echo
echo "== empty src/ (fallback placeholder)"
EMPTY="${WORK}/empty"
mkdir -p "${EMPTY}"
cp -r "${ROOT_DIR}/CMakeLists.txt" "${ROOT_DIR}/cmake" "${ROOT_DIR}/include" \
      "${ROOT_DIR}/tests" "${EMPTY}/"
mkdir -p "${EMPTY}/src/core" "${EMPTY}/src/soft" "${EMPTY}/src/modes" \
         "${EMPTY}/src/aead" "${EMPTY}/src/x86" "${EMPTY}/src/arm"
cmake -S "${EMPTY}" -B "${EMPTY}/build" -G Ninja -DAEAD_BUILD_TESTS=ON \
      > "${EMPTY}/configure.log" 2>&1
empty_rc=$?
echo "  configure rc=${empty_rc}"
if [ "${empty_rc}" -eq 0 ]; then
    grep -q 'no sources found' "${EMPTY}/configure.log" &&
        echo "  OK    fallback placeholder path taken" ||
        echo "  note  fallback message not seen"
    # The scope of this case is CONFIGURATION, not a full build.  The point is
    # that an empty src/ must not abort CMake: the tree generates
    # src/generated/aead_placeholder.c and finishes configuring.  A full build
    # of that tree cannot succeed and must not be attempted -- the stripped
    # copy carries no src/*_internal.h headers, so tests/pq/*.c fail to include
    # them.  The original code ran `cmake --build` anyway, echoed its exit code
    # and ignored it, so a genuine failure printed "build rc=1" while the script
    # still ended with RESULT: PASS (found in SP169).  Assert what is in scope
    # and say explicitly that the build is out of scope.
    if grep -q 'generated a placeholder' "${EMPTY}/configure.log" 2>/dev/null &&
       [ -f "${EMPTY}/build/generated/aead_placeholder.c" ]; then
        echo "  OK    placeholder source generated at <build>/generated/"
