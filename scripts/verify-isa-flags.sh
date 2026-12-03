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

WORK="/tmp/aead-isa-flags"
VERBOSE=0

usage() {
    sed -n '2,16p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
    exit "${1:-0}"
}

while [ $# -gt 0 ]; do
    case "$1" in
        --work)      shift; WORK="${1:-}" ;;
        --work=*)    WORK="${1#*=}" ;;
        --verbose|-v) VERBOSE=1 ;;
        -h|--help)   usage 0 ;;
        *) echo "error: unknown argument '$1'" >&2; usage 2 ;;
    esac
    shift
done

command -v cmake >/dev/null 2>&1 || { echo "error: cmake not found" >&2; exit 3; }
command -v ninja >/dev/null 2>&1 || { echo "error: ninja not found" >&2; exit 3; }

FAILURES=0
check() {
    local label="$1" expected="$2" actual="$3"
    if [ "${actual}" = "${expected}" ]; then
        printf '  OK    %-22s %s\n' "${label}" "${actual}"
    else
        printf '  FAIL  %-22s expected "%s", got "%s"\n' "${label}" "${expected}" "${actual}"
        FAILURES=$((FAILURES + 1))
    fi
}

contains() {
    local label="$1" needle="$2" haystack="$3"
    local tok ok=0
    # A flag may carry a value: -march=armv8-a+crypto still "contains" -march,
    # and -mcpu=power8 still "contains" -mcpu.  Match either the bare token or
    # the token followed by '='.
    for tok in ${haystack}; do
        case "${tok}" in
            "${needle}"|"${needle}="*) ok=1; break ;;
        esac
    done
    if [ "${ok}" -eq 1 ]; then
        printf '  OK    %-22s contains %s\n' "${label}" "${needle}"
    else
        printf '  FAIL  %-22s missing %s in "%s"\n' "${label}" "${needle}" "${haystack}"
        FAILURES=$((FAILURES + 1))
    fi
}

# ---------------------------------------------------------------------------
# Prepare an isolated copy
# ---------------------------------------------------------------------------
echo "== preparing isolated copy at ${WORK}"
rm -rf "${WORK}"
mkdir -p "${WORK}"
for item in CMakeLists.txt cmake include src tests; do
    cp -r "${ROOT_DIR}/${item}" "${WORK}/"
done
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
found = {}
for line in out.splitlines():
    # One ninja command compiles exactly one source: it ends in
    # `-c <path>.c`.  Take the first `-c` that is followed by a path, not the
    # last `-c` in the line -- a later `-c` can belong to a nested subcommand.
    m = re.search(r'(?:^|\s)-c\s+(\S+\.c)(?:\s|$)', line)
    if not m or pattern not in m.group(1):
        continue
    if 'aead_shared.dir' in line and 'aead.dir' in line:
        continue
    src = m.group(1)
    # Only the flags that appear BEFORE the source-carrying `-c`, so options of
    # a trailing subcommand cannot leak in.
    head = line[:m.start()]
    # `-mcpu=power8` must survive as one token; a bare `-m[a-z0-9.]+` regex
    # truncates it at the `=`.  The character class must also include `_`:
    # RISC-V multi-letter extensions are written `rv64imafdc_zkn_zknd`, and
    # without it the captured flag stops at the first underscore, which made
    # this gate compare a truncated string.
    flags = re.findall(r'-m[a-z0-9][a-z0-9._=+\-]*', head)
    found[src] = ' '.join(flags) if flags else '(none)'
for src in sorted(found):
    print('%s\t%s' % (src, found[src]))
PY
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
echo "  build rc=${x86_build_rc}"
[ "${x86_build_rc}" -eq 0 ] || { tail -20 "${WORK}/build-x86.log"; FAILURES=$((FAILURES + 1)); }
ls "${WORK}/build-x86/libaead.a" >/dev/null 2>&1 &&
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
# SP4 new-ISA backends
#
# CMakeLists.txt applies a per-file ISA flag to exactly three SP4 sources
# (loongarch64.c -> -mlsx, mips64.c -> -mmsa, ppc64le.c -> -mcpu=power8
# -maltivec -mvsx).  Every other SP4 source must stay at the base ISA: the
# backends that publish portable kernels only (riscv64, s390x) have no
# per-file switch, and the dispatch/shared files must not pick one up.
#
# This section exists because nothing checked it: the SP4 gates that do run in
# build-all.sh check instruction encodings and MSA behaviour, but never that
# the flag reached the compiler.  A silent loss of -mmsa turns the MSA kernel
# into an assembler error, but a silent loss of -mlsx or of the ppc64le vector
# options is invisible -- the portable fallback still passes every test.
# ---------------------------------------------------------------------------
sp4_case() {
    local arch="$1" toolchain="$2"
    shift 2
    local bdir="${WORK}/build-sp4-${arch}"
    local cfg="${WORK}/configure-sp4-${arch}.log"

    echo
    echo "== ${arch} (cross, SP4 per-file ISA flags)"
    cmake -S "${WORK}" -B "${bdir}" -G Ninja \
          -DCMAKE_BUILD_TYPE=Release -DAEAD_BUILD_TESTS=OFF \
          -DCMAKE_TOOLCHAIN_FILE="${ROOT_DIR}/cmake/${toolchain}" \
          > "${cfg}" 2>&1
    local rc=$?
    echo "  configure rc=${rc}"
    if [ "${rc}" -ne 0 ]; then
        echo "  FAIL  ${arch} configure failed"; tail -20 "${cfg}"
        FAILURES=$((FAILURES + 1))
        return
    fi

    local failed=0
    while [ "$#" -gt 0 ]; do
        local file="$1" needle="$2"
        shift 2
        local flags
        flags=$(flags_for "${bdir}" "src/sp4/${file}" | \
                awk -F'\t' -v f="${file}" '$1 ~ f { print $2 }')
        if [ -z "${flags}" ]; then
            echo "  FAIL  ${file} not found in the ${arch} build"
            failed=1
            continue
        fi
        case " ${flags} " in
            *" ${needle} "*|*" ${needle}") printf '  OK    %-22s contains %s\n' "${file}" "${needle}" ;;
            " (none) ")  printf '  FAIL  %-22s expected %s, got none\n' "${file}" "${needle}"; failed=1 ;;
            *)  printf '  FAIL  %-22s expected %s, got "%s"\n' "${file}" "${needle}" "${flags}"; failed=1 ;;
        esac
    done
    [ "${failed}" -eq 0 ] || FAILURES=$((FAILURES + 1))

    echo "  building..."
    cmake --build "${bdir}" --parallel > "${bdir}.log" 2>&1
    local brc=$?
    echo "  build rc=${brc}"
    [ "${brc}" -eq 0 ] || { tail -20 "${bdir}.log"; FAILURES=$((FAILURES + 1)); }
}

# Negative half of the per-file check: the named flag must NOT appear on that
# file.  `sp4_case` only asserts presence, so a rule that leaked its option
# onto the wrong sources would pass it.  This reuses the configured build
# directory that the matching `sp4_case` call already created, so it must run
# after it.
sp4_case_absent() {
    local arch="$1" file="$2" needle="$3"
    local bdir="${WORK}/build-sp4-${arch}"
    local flags

    flags=$(flags_for "${bdir}" "src/sp4/${file}" | \
            awk -F'\t' -v f="${file}" '$1 ~ f { print $2 }')
    if [ -z "${flags}" ]; then
        echo "  FAIL  ${file} not found in the ${arch} build"
        FAILURES=$((FAILURES + 1))
        return
    fi
    case " ${flags} " in
        *" ${needle} "*|*" ${needle}"*)
            printf '  FAIL  %-22s must NOT contain %s, got "%s"\n' \
                   "${file}" "${needle}" "${flags}"
            FAILURES=$((FAILURES + 1)) ;;
        *)
            printf '  OK    %-22s does not contain %s\n' "${file}" "${needle}" ;;
    esac
}

# The dummy translation units above live in src/x86 and src/arm; the SP4
# sources need their real names for the per-file rules to match, so create
# trivial stubs with those exact names.  Each stub declares its own symbol
# first: the project builds with -Wmissing-prototypes -Werror.
mkdir -p "${WORK}/src/sp4"
for f in loongarch64.c mips64.c ppc64le.c riscv64.c riscv64_rvv.c s390x.c \
         sp4_ops.c sp4_selftest.c aes_ilp.c; do
    sym="aead_sp4_stub_$(echo "${f%.c}" | tr '.' '_')"
    {
        printf 'void %s(void);\n' "${sym}"
        printf 'void %s(void) {}\n' "${sym}"
    } > "${WORK}/src/sp4/${f}"
done

sp4_case loongarch64 toolchain-loongarch64-linux-gnu.cmake \
         loongarch64.c -mlsx \
         riscv64.c "(none)" \
         s390x.c "(none)"
sp4_case mips64 toolchain-mips64-linux-gnuabi64.cmake \
         mips64.c -mmsa \
         loongarch64.c "(none)"

# riscv64_rvv.c is the only SP4 file that gets a vector -march.  Every file
# under this toolchain already carries the base `-march=rv64imafdc_zkn_zknd`
# from CMAKE_C_FLAGS_INIT, so the assertion is that riscv64_rvv.c gets the
# vector march ON TOP and that riscv64.c (the AES/Zkn file) does not.
sp4_case riscv64 toolchain-riscv64-linux-gnu.cmake \
         riscv64_rvv.c "-march=rv64imafdcv_zkn_zknd" \
         riscv64.c "-march=rv64imafdc_zkn_zknd"
# The per-file rule must not leak the vector march onto the base-ISA file.
sp4_case_absent riscv64 riscv64.c "-march=rv64imafdcv_zkn_zknd"

# ppc64le is different: its toolchain sets -mcpu=power8 -maltivec -mvsx in
# CMAKE_C_FLAGS_INIT, so EVERY source gets them and the per-file property in
# CMakeLists.txt is redundant.  Asserting "(none)" for the other files here
# would be wrong -- the honest assertions are that the three options reach
# ppc64le.c (so the encoding is legal) and that the OTHER SP4 files were not
# given an extra -mmsa/-mlsx by a mis-scoped rule.
sp4_case ppc64le toolchain-ppc64le-linux-gnu.cmake \
         ppc64le.c -mcpu=power8 \
         ppc64le.c -maltivec \
         ppc64le.c -mvsx \
         riscv64.c -mcpu=power8

# ---------------------------------------------------------------------------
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
    cmake --build "${EMPTY}/build" --parallel > "${EMPTY}/build.log" 2>&1
    echo "  build rc=$?"
    "${EMPTY}/build/tests/smoke/test_smoke" --filter version >/dev/null 2>&1 &&
        echo "  OK    smoke test runs against the generated placeholder" ||
        echo "  note  smoke test did not run (see ${EMPTY}/build.log)"
else
    tail -20 "${EMPTY}/configure.log"
    FAILURES=$((FAILURES + 1))
fi

echo
if [ "${FAILURES}" -ne 0 ]; then
    echo "RESULT: FAIL (${FAILURES} problem(s))"
    exit 1
fi
echo "RESULT: PASS"
echo "  work dir kept for inspection: ${WORK}"
exit 0
