#!/usr/bin/env bash
#
# s390x big-endian regression gate.
#
# s390x is the only big-endian target in the build matrix. Every other target
# (x86-64, aarch64) is little-endian, so a host-endianness assumption in the
# portable code -- reading a byte buffer through a native uint32_t, a memcpy
# into a word, a union pun -- is invisible to the native and aarch64 runs.
# This script is the permanent gate for that class of bug: it cross-compiles
# the portable library plus the whole C test suite with s390x-linux-gnu-gcc and
# executes every test binary under qemu-s390x.
#
# It deliberately does NOT use CMake. The s390x sysroot is a plain gcc-cross
# package and may lack the CMake toolchain plumbing; a direct compile is also
# exactly what this gate needs (same sources, same warning flags, no
# per-architecture ISA options).
#
# Usage:
#   scripts/build-s390x-endian.sh [--list] [--quick] [--only <pattern>]
#                                 [--log <file>] [--tree <dir>] [--jobs N]
#                                 [--timeout <seconds>] [--backend <name>]
#                                 [--verbose]
#
#   --quick    portable core (tests/soft) and AEAD layer (tests/aead) only;
#              skips tests/modes, tests/smoke, tests/selftest and tests/api.
#   --list     print toolchain, test groups and the expected-outcome manifest,
#              then exit 0.
#   --only     run only test binaries whose name contains <pattern>.
#   --tree     source tree to build (default: this checkout). Used by
#              scripts/verify-s390x-gate.sh to build a mutated copy without
#              touching the real sources.
#   --backend  value exported as AEAD_FORCE_BACKEND (default: unset = auto).
#
# Environment (dynamic configuration, all optional):
#   AEAD_S390X_CC        cross compiler         (default s390x-linux-gnu-gcc)
#   AEAD_S390X_QEMU      emulator               (default qemu-s390x)
#   AEAD_S390X_SYSROOT   emulator -L sysroot    (default /usr/s390x-linux-gnu)
#   AEAD_S390X_EXPECT    expectation manifest   (default tests/qemu-s390x.expect)
#   AEAD_S390X_JOBS      parallel compile/run slots (default: nproc, max 8)
#
# Expected-outcome manifest (tests/qemu-s390x.expect):
#   <test-name-glob> s390x[,<cpu>...] [PASS|PARTIAL|SKIP] [exempt=<case>[,<case>...]]
#
#   PASS     (default) the binary must exit 0 with a harness summary and zero
#            failed checks.
#   PARTIAL  the binary must run, and may fail ONLY in the listed cases. Every
#            other case must pass. Used for architecture assumptions that are
#            unrelated to byte order (documented with a # reason).
#   SKIP     the binary is not built or not run on s390x; the reason must be
#            written on the same line.
#
# Exit status:
#   0  every executed test behaved as expected, or the toolchain is absent
#      (prints SKIPPED and does not block other environments)
#   1  at least one unexpected failure
#   2  usage error
#   3  build error (compile or link)
#
set -uo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

TREE="${ROOT_DIR}"
QUICK=0
LIST_ONLY=0
ONLY_PATTERN=""
LOG_FILE=""
JOBS="${AEAD_S390X_JOBS:-}"
VERBOSE=0
TIMEOUT_S=300
FORCE_BACKEND=""
EXPECT_OVERRIDE=""

CROSS_CC="${AEAD_S390X_CC:-s390x-linux-gnu-gcc}"
EMU="${AEAD_S390X_QEMU:-qemu-s390x}"
SYSROOT="${AEAD_S390X_SYSROOT:-/usr/s390x-linux-gnu}"

usage() {
    sed -n '2,56p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
    exit "${1:-0}"
}

while [ $# -gt 0 ]; do
    case "$1" in
        --list)          LIST_ONLY=1 ;;
        --quick)         QUICK=1 ;;
        --only)          shift; ONLY_PATTERN="${1:-}" ;;
        --only=*)        ONLY_PATTERN="${1#*=}" ;;
        --log)           shift; LOG_FILE="${1:-}" ;;
        --log=*)         LOG_FILE="${1#*=}" ;;
        --tree)          shift; TREE="${1:-}" ;;
        --tree=*)        TREE="${1#*=}" ;;
        --jobs)          shift; JOBS="${1:-}" ;;
        --jobs=*)        JOBS="${1#*=}" ;;
        --timeout)       shift; TIMEOUT_S="${1:-}" ;;
        --timeout=*)     TIMEOUT_S="${1#*=}" ;;
        --backend)       shift; FORCE_BACKEND="${1:-}" ;;
        --backend=*)     FORCE_BACKEND="${1#*=}" ;;
        --expect)        shift; EXPECT_OVERRIDE="${1:-}" ;;
        --verbose|-v)    VERBOSE=1 ;;
        -h|--help)       usage 0 ;;
        *) echo "error: unknown argument '$1'" >&2; usage 2 ;;
    esac
    shift
done

case "${TIMEOUT_S}" in
    ''|*[!0-9]*) echo "error: --timeout must be a positive integer" >&2; exit 2 ;;
esac

if [ ! -d "${TREE}" ]; then
    echo "error: source tree '${TREE}' does not exist" >&2
    exit 2
fi
TREE="$(cd "${TREE}" && pwd)"

if [ -z "${JOBS}" ]; then
    JOBS="$(nproc 2>/dev/null || echo 4)"
fi
case "${JOBS}" in
    ''|*[!0-9]*) echo "error: --jobs must be a positive integer" >&2; exit 2 ;;
esac
[ "${JOBS}" -lt 1 ] && JOBS=1
[ "${JOBS}" -gt 8 ] && JOBS=8

BUILD_DIR="${TREE}/build/s390x-endian"
OBJ_DIR="${BUILD_DIR}/obj"
BIN_DIR="${BUILD_DIR}/bin"
RUN_DIR="${BUILD_DIR}/run"

EXPECT_FILE="${EXPECT_OVERRIDE:-${AEAD_S390X_EXPECT:-${TREE}/tests/qemu-s390x.expect}}"
if [ ! -f "${EXPECT_FILE}" ] && [ -f "${ROOT_DIR}/tests/qemu-s390x.expect" ]; then
    EXPECT_FILE="${ROOT_DIR}/tests/qemu-s390x.expect"
fi

CFLAGS=(-std=c99 -O2 -Wall -Wextra -Werror
        -DAEAD_TESTING=1
        -I"${TREE}/include"
        -I"${TREE}/src/core"
        -I"${TREE}/src/aead"
        -I"${TREE}/src/modes"
        -I"${TREE}/tests"
        -I"${TREE}/tests/harness"
        -I"${TREE}/tests/aead"
        -I"${TREE}/tests/modes")

# ---------------------------------------------------------------------------
# Test discovery (mirrors tests/CMakeLists.txt, C only)
#
# Two kinds of test binaries are supported:
#   harness  registers cases via AEAD_TEST() and links the harness runner; the
#            verdict requires the "harness:" summary and zero failed checks.
#   standalone  provides its own main() (a self-contained probe, e.g.
#            tests/api/test_be_kat.c); the verdict is exit status 0 plus the
#            absence of a "FAIL" line. Detected by the presence of "int main("
#            in the source, so a new probe needs no script change.
# ---------------------------------------------------------------------------
TEST_SRCS=()
TEST_GROUPS=()
TEST_KINDS=()

add_test_glob() {
    local group="$1"
    shift
    local f kind
    for f in "$@"; do
        [ -f "${f}" ] || continue
        case "$(basename "${f}")" in
            test_aead_diff.c|test_digest_openssl.c|test_digest_sm3_openssl.c|test_digest_sm3_batch_openssl.c)
                # TEST-ONLY differential binaries: link the target's OpenSSL,
                # which the s390x sysroot does not ship.  Both digest
                # differential tests are also gated on OpenSSL_FOUND in
                # tests/digest/CMakeLists.txt, so neither is part of the cross
                # test set.  Missing the sm3 one here made the whole gate fail
                # to build, because the cross compiler then picked up the HOST
                # <openssl/evp.h> and could not find the matching
                # <openssl/opensslconf.h>.  Covered by
                # tests/qemu-s390x.expect (SKIP).
                continue
                ;;
            test_blake2b_avx2_bulk.c)
                # x86-64 only.  The kernel symbol exists only in src/x86 and
                # only under -mavx2, and this file includes
                # "aead_x86_digest_internal.h" unconditionally -- unlike
                # test_digest_sm3_batch.c, which wraps the same include in
                # #if defined(AEAD_ARCH_X86_64).  CMake registers it only under
                # if(AEAD_ARCH_X86_64) (tests/digest/CMakeLists.txt), so a
                # non-x86 build must skip it; without this entry the cross
                # compile fails with "No such file or directory" and takes the
                # whole gate down.  Covered by tests/qemu-s390x.expect (SKIP).
                continue
                ;;
        esac
        kind="harness"
        if grep -qE '^[[:space:]]*int[[:space:]]+main[[:space:]]*\(' "${f}" 2>/dev/null; then
            kind="standalone"
        fi
        TEST_SRCS+=("${f}")
        TEST_GROUPS+=("${group}")
        TEST_KINDS+=("${kind}")
    done
}

shopt -s nullglob
add_test_glob core  "${TREE}"/tests/smoke/test_*.c "${TREE}"/tests/selftest/test_*.c
add_test_glob soft  "${TREE}"/tests/soft/test_*.c
add_test_glob pq    "${TREE}"/tests/pq/test_*.c
add_test_glob modes "${TREE}"/tests/modes/test_*.c
add_test_glob aead  "${TREE}"/tests/aead/test_*.c
add_test_glob api   "${TREE}"/tests/api/test_*.c
add_test_glob digest "${TREE}"/tests/digest/test_*.c
shopt -u nullglob

LIB_SRCS=()
for f in "${TREE}"/src/core/*.c "${TREE}"/src/soft/*.c \
         "${TREE}"/src/modes/*.c "${TREE}"/src/aead/*.c; do
    [ -f "${f}" ] || continue
    LIB_SRCS+=("${f}")
done

HARNESS_SRCS=()
for f in "${TREE}"/tests/harness/*.c; do
    [ -f "${f}" ] || continue
    HARNESS_SRCS+=("${f}")
done

# ---------------------------------------------------------------------------
# Expected-outcome manifest
# ---------------------------------------------------------------------------
EXPECT_PATTERNS=()
EXPECT_KINDS=()
EXPECT_EXEMPT=()
EXPECT_CHECK=()
EXPECT_LINES=()

load_expectations() {
    [ -f "${EXPECT_FILE}" ] || return 0
    local line pattern rest kind exempt check tok
    while IFS= read -r line; do
        line="${line%%#*}"
        line="$(printf '%s' "${line}" | sed 's/^[[:space:]]*//; s/[[:space:]]*$//')"
        [ -n "${line}" ] || continue

        pattern="${line%%[[:space:]]*}"
        rest="$(printf '%s' "${line#"${pattern}"}" | sed 's/^[[:space:]]*//')"
        # Second column is the cpu list; the gate only applies to s390x.
        rest="$(printf '%s' "${rest#*[[:space:]]}" 2>/dev/null || true)"

        kind="PASS"
        exempt=""
        check=""
        for tok in ${rest}; do
            case "${tok}" in
                PASS|PARTIAL|SKIP) kind="${tok}" ;;
                exempt=*)          exempt="${tok#exempt=}" ;;
                check=*)           check="${tok#check=}" ;;
                *) ;;
            esac
        done

        EXPECT_PATTERNS+=("${pattern}")
        EXPECT_KINDS+=("${kind}")
        EXPECT_EXEMPT+=("${exempt}")
        EXPECT_CHECK+=("${check}")
        EXPECT_LINES+=("${line}")
    done < "${EXPECT_FILE}"
}

# expectation_lookup <test-name> -> "<KIND>|<EXEMPT>|<CHECK>"
expectation_lookup() {
    local name="$1" i
    for i in "${!EXPECT_PATTERNS[@]}"; do
        # shellcheck disable=SC2059
        if [[ "${name}" == ${EXPECT_PATTERNS[$i]} ]]; then
            printf '%s|%s|%s' "${EXPECT_KINDS[$i]}" "${EXPECT_EXEMPT[$i]}" "${EXPECT_CHECK[$i]}"
            return 0
        fi
    done
    printf 'PASS||'
}

load_expectations

# ---------------------------------------------------------------------------
# --list
# ---------------------------------------------------------------------------
if [ "${LIST_ONLY}" -eq 1 ]; then
    echo "s390x big-endian gate"
    echo
    echo "compiler : ${CROSS_CC}$(command -v "${CROSS_CC}" >/dev/null 2>&1 && echo " ($(command -v "${CROSS_CC}"))" || echo " (NOT FOUND)")"
    echo "emulator : ${EMU} -L ${SYSROOT}$(command -v "${EMU}" >/dev/null 2>&1 && echo " ($(command -v "${EMU}"))" || echo " (NOT FOUND)")"
    echo "tree     : ${TREE}"
    echo "build dir: ${BUILD_DIR}"
    echo "quick    : ${QUICK}"
    echo "timeout  : ${TIMEOUT_S}s"
    echo
    echo "groups (quick runs soft + aead only):"
    echo "  core  : tests/smoke + tests/selftest   (full run only)"
    echo "  soft  : portable core primitives      (always)"
    echo "  modes : block modes + streaming       (full run only)"
    echo "  aead  : AEAD constructions            (always)"
    echo "  api   : public-API completion tests   (full run only)"
    echo "  digest: generic digest/XOF layer       (always)"
    echo
    echo "tests:"
    local_i=0
    for src in "${TEST_SRCS[@]}"; do
        name="$(basename "${src}" .c)"
        info="$(expectation_lookup "${name}")"
        printf '  %-24s %-6s %-11s %s\n' "${name}" "${TEST_GROUPS[$local_i]}" \
            "${TEST_KINDS[$local_i]}" "${info%%|*}"
        local_i=$((local_i + 1))
    done
    echo
    echo "expected-outcome manifest: ${EXPECT_FILE}"
    if [ -f "${EXPECT_FILE}" ]; then
        sed 's/^/  /' "${EXPECT_FILE}"
    else
        echo "  (absent: every test must PASS)"
    fi
    exit 0
fi

# ---------------------------------------------------------------------------
# Tool availability: SKIP, never block another environment
# ---------------------------------------------------------------------------
missing=()
command -v "${CROSS_CC}" >/dev/null 2>&1 || missing+=("${CROSS_CC} (apt install gcc-s390x-linux-gnu)")
command -v "${EMU}" >/dev/null 2>&1      || missing+=("${EMU} (apt install qemu-user)")
[ -d "${SYSROOT}" ]                     || missing+=("sysroot ${SYSROOT} (apt install libc6-dev-s390x-cross)")

if [ "${#missing[@]}" -ne 0 ]; then
    echo "SKIPPED: s390x big-endian gate (missing toolchain)"
    for m in "${missing[@]}"; do
        echo "  missing: ${m}"
    done
    echo "SKIPPED"
    exit 0
fi

# ---------------------------------------------------------------------------
# Logging
# ---------------------------------------------------------------------------
if [ -n "${LOG_FILE}" ]; then
    mkdir -p "$(dirname "${LOG_FILE}")"
    : > "${LOG_FILE}"
fi

log() {
    if [ -n "${LOG_FILE}" ]; then
        printf '%s\n' "$*" >> "${LOG_FILE}"
    fi
}

say() {
    printf '%s\n' "$*"
    log "$*"
}

rm -rf "${BUILD_DIR}"
mkdir -p "${OBJ_DIR}" "${BIN_DIR}" "${RUN_DIR}"

say "== s390x big-endian gate"
say "   compiler : ${CROSS_CC}"
say "   emulator : ${EMU} -L ${SYSROOT}"
say "   tree     : ${TREE}"
say "   mode     : $([ "${QUICK}" -eq 1 ] && echo quick || echo full)"
say "   jobs     : ${JOBS}"
say ""

# ---------------------------------------------------------------------------
# Parallel helpers
# ---------------------------------------------------------------------------
pids=()
pool_add() {
    "$@" &
    pids+=("$!")
    if [ "${#pids[@]}" -ge "${JOBS}" ]; then
        wait "${pids[0]}" 2>/dev/null
        pids=("${pids[@]:1}")
    fi
}

pool_wait() {
    local p
    for p in "${pids[@]+"${pids[@]}"}"; do
        wait "${p}" 2>/dev/null
    done
    pids=()
}

obj_name() {
    printf '%s' "$(printf '%s' "$1" | sed 's#/#_#g; s#\.c$##')"
}

compile_one() {
    local src="$1" obj="$2" err="$3"
    "${CROSS_CC}" "${CFLAGS[@]}" -c "${src}" -o "${obj}" 2>"${err}"
}

# ---------------------------------------------------------------------------
# Compile the library
# ---------------------------------------------------------------------------
say "== build: library"
for src in "${LIB_SRCS[@]+"${LIB_SRCS[@]}"}" "${HARNESS_SRCS[@]+"${HARNESS_SRCS[@]}"}"; do
    o="${OBJ_DIR}/$(obj_name "${src}").o"
    pool_add compile_one "${src}" "${o}" "${o}.err"
done
pool_wait

BUILD_ERRORS=0
for err in "${OBJ_DIR}"/*.err; do
    [ -f "${err}" ] || continue
    [ -s "${err}" ] || continue
    BUILD_ERRORS=$((BUILD_ERRORS + 1))
    say "   COMPILE FAILED: $(basename "${err}" .err)"
    sed 's/^/     ! /' "${err}" | head -20 | while IFS= read -r l; do say "${l}"; done
done
if [ "${BUILD_ERRORS}" -ne 0 ]; then
    say "RESULT: BUILD FAILED (${BUILD_ERRORS} translation unit(s))"
    exit 3
fi

LIB_OBJS=()
for src in "${LIB_SRCS[@]+"${LIB_SRCS[@]}"}"; do
    LIB_OBJS+=("${OBJ_DIR}/$(obj_name "${src}").o")
done
HARNESS_OBJS=()
for src in "${HARNESS_SRCS[@]+"${HARNESS_SRCS[@]}"}"; do
    HARNESS_OBJS+=("${OBJ_DIR}/$(obj_name "${src}").o")
done

# ---------------------------------------------------------------------------
# Link the tests (respecting --quick / --only)
# ---------------------------------------------------------------------------
SELECTED_SRCS=()
SELECTED_NAMES=()
SELECTED_KINDS=()
i=0
for src in "${TEST_SRCS[@]+"${TEST_SRCS[@]}"}"; do
    group="${TEST_GROUPS[$i]}"
    kind="${TEST_KINDS[$i]}"
    i=$((i + 1))
    if [ "${QUICK}" -eq 1 ] && [ "${group}" != "soft" ] && [ "${group}" != "aead" ] \
       && [ "${group}" != "digest" ]; then
        continue
    fi
    name="$(basename "${src}" .c)"
    if [ -n "${ONLY_PATTERN}" ]; then
        case "${name}" in
            *"${ONLY_PATTERN}"*) ;;
            *) continue ;;
        esac
    fi
    info="$(expectation_lookup "${name}")"
    if [ "${info%%|*}" = "SKIP" ]; then
        continue
    fi
    SELECTED_SRCS+=("${src}")
    SELECTED_NAMES+=("${name}")
    SELECTED_KINDS+=("${kind}")
done

if [ "${#SELECTED_SRCS[@]}" -eq 0 ]; then
    say "error: no test selected (--only '${ONLY_PATTERN}', --quick ${QUICK})" >&2
    exit 2
fi

say "== build: tests (${#SELECTED_SRCS[@]})"
link_one() {
    local src="$1" bin="$2" err="$3" kind="$4"
    shift 4
    # Extra per-test defines (mirrors the target_compile_definitions calls in
    # tests/*/CMakeLists.txt; only the public-API hook test needs one).
    # A standalone probe brings its own main(), so the harness runner must not
    # be linked (two mains would collide).
    local objs=("${LIB_OBJS[@]}")
    if [ "${kind}" = "harness" ]; then
        objs+=("${HARNESS_OBJS[@]}")
    fi
    "${CROSS_CC}" "${CFLAGS[@]}" "$@" "${src}" "${objs[@]}" -o "${bin}" 2>"${err}"
}

for idx in "${!SELECTED_SRCS[@]}"; do
    src="${SELECTED_SRCS[$idx]}"
    name="${SELECTED_NAMES[$idx]}"
    kind="${SELECTED_KINDS[$idx]}"
    extra=()
    case "$(basename "${src}")" in
        test_api_core.c) extra=(-DAEAD_ENABLE_TEST_HOOKS=1) ;;
    esac
    pool_add link_one "${src}" "${BIN_DIR}/${name}" "${RUN_DIR}/${name}.link.err" \
        "${kind}" "${extra[@]+"${extra[@]}"}"
done
pool_wait

for err in "${RUN_DIR}"/*.link.err; do
    [ -f "${err}" ] || continue
    [ -s "${err}" ] || continue
    say "   LINK FAILED: $(basename "${err}" .link.err)"
    sed 's/^/     ! /' "${err}" | head -20 | while IFS= read -r l; do say "${l}"; done
    BUILD_ERRORS=$((BUILD_ERRORS + 1))
done
if [ "${BUILD_ERRORS}" -ne 0 ]; then
    say "RESULT: BUILD FAILED (${BUILD_ERRORS} test binary/binaries)"
    exit 3
fi
say ""

# ---------------------------------------------------------------------------
# Run under qemu-s390x
# ---------------------------------------------------------------------------
say "== run: qemu-s390x (big-endian)"
run_one() {
    local name="$1"
    local rc
    {
        AEAD_FORCE_BACKEND="${FORCE_BACKEND}" \
        AEAD_TEST_VERBOSE=0 \
        timeout "${TIMEOUT_S}" "${EMU}" -L "${SYSROOT}" "${BIN_DIR}/${name}" \
            >"${RUN_DIR}/${name}.out" 2>"${RUN_DIR}/${name}.err"
    } 2>/dev/null
    rc=$?
    printf '%s\n' "${rc}" > "${RUN_DIR}/${name}.rc"
}

for name in "${SELECTED_NAMES[@]}"; do
    pool_add run_one "${name}"
done
pool_wait

# ---------------------------------------------------------------------------
# Verdicts
# ---------------------------------------------------------------------------
TOTAL=0
PASSED=0
FAILED=0
SKIPPED=0
CASES=0
FAIL_NAMES=()

# failing_checks <output> -> one "case<TAB>file:line<TAB>expression" per failed
# check, using the harness output format:
#   [ RUN      ] case_name
#     FAIL file:line: expression
#   [  FAILED  ] case_name (N failed check(s))
failing_checks() {
    awk '
        /^\[ RUN      \] / { case_name = $0; sub(/^\[ RUN      \] /, "", case_name); next }
        /^  FAIL / {
            rest = $0; sub(/^  FAIL /, "", rest);
            if (match(rest, /^[^:]+:[0-9]+: /)) {
                loc = substr(rest, 1, RLENGTH - 2);
                expr = substr(rest, RLENGTH + 1);
            } else {
                loc = rest; expr = rest;
            }
            printf "%s\t%s\t%s\n", case_name, loc, expr;
            next;
        }
    ' "$1" 2>/dev/null
}

# test_kind_of <name> -> harness|standalone
test_kind_of() {
    local n="$1" j
    for j in "${!SELECTED_NAMES[@]}"; do
        if [ "${SELECTED_NAMES[$j]}" = "${n}" ]; then
            printf '%s' "${SELECTED_KINDS[$j]}"
            return 0
        fi
    done
    printf 'harness'
}

for name in "${SELECTED_NAMES[@]}"; do
    TOTAL=$((TOTAL + 1))
    rc="$(cat "${RUN_DIR}/${name}.rc" 2>/dev/null || echo 99)"
    out="${RUN_DIR}/${name}.out"
    err="${RUN_DIR}/${name}.err"
    info="$(expectation_lookup "${name}")"
    kind="${info%%|*}"
    rest="${info#*|}"
    exempt="${rest%%|*}"
    allowed_check="${rest#*|}"
    bin_kind="$(test_kind_of "${name}")"

    cases="$(sed -n 's/.*harness: \([0-9][0-9]*\) run.*/\1/p' "${out}" 2>/dev/null | tail -n1)"
    [ -n "${cases}" ] && CASES=$((CASES + cases))

    verdict=""
    if [ "${bin_kind}" = "standalone" ]; then
        # A self-contained probe: exit 0 and no "FAIL" line.
        if [ "${rc}" = "0" ] && ! grep -q '^FAIL' "${out}" 2>/dev/null; then
            verdict="PASS"
            PASSED=$((PASSED + 1))
        elif [ "${rc}" = "124" ]; then
            verdict="FAIL(timeout ${TIMEOUT_S}s)"
        elif [ "${rc}" = "132" ]; then
            verdict="FAIL(SIGILL)"
        elif [ "${rc}" = "139" ]; then
            verdict="FAIL(SIGSEGV)"
        else
            verdict="FAIL(rc=${rc})"
        fi
    elif [ "${rc}" = "0" ] && grep -q '^harness: ' "${out}" 2>/dev/null \
       && ! grep -q '^\[  FAILED  \]' "${out}" 2>/dev/null; then
        verdict="PASS"
        PASSED=$((PASSED + 1))
    elif [ "${kind}" = "PARTIAL" ] && [ -n "${exempt}" ]; then
        # A PARTIAL entry must name the exact failing check(s), not just the
        # case: every failing check must belong to an exempt case AND match the
        # check= pattern, so a new assertion inside the same case cannot hide
        # behind the exemption.
        bad=0
        seen=0
        while IFS=$'\t' read -r c line expr; do
            [ -n "${c}" ] || continue
            seen=$((seen + 1))
            case ",${exempt}," in
                *",${c},"*) ;;
                *) bad=1; continue ;;
            esac
            if [ -n "${allowed_check}" ]; then
                matched=0
                IFS=',' read -r -a pats <<< "${allowed_check}"
                for p in "${pats[@]}"; do
                    case "${expr} ${line}" in
                        *"${p}"*) matched=1 ;;
                    esac
                done
                [ "${matched}" -eq 1 ] || bad=1
            fi
        done <<< "$(failing_checks "${out}")"

        failed_cases="$(sed -n 's/^\[  FAILED  \] \([A-Za-z0-9_]*\).*/\1/p' "${out}" 2>/dev/null)"
        if [ "${seen}" -gt 0 ] && [ "${bad}" -eq 0 ] \
           && grep -q '^harness: ' "${out}" 2>/dev/null; then
            verdict="PASS(partial: $(printf '%s' "${failed_cases}" | tr '\n' ',' | sed 's/,$//') exempt)"
            PASSED=$((PASSED + 1))
        else
            verdict="FAIL(rc=${rc}, unexpected cases/checks)"
        fi
    elif [ "${rc}" = "124" ]; then
        verdict="FAIL(timeout ${TIMEOUT_S}s)"
    elif [ "${rc}" = "132" ]; then
        verdict="FAIL(SIGILL)"
    elif [ "${rc}" = "139" ]; then
        verdict="FAIL(SIGSEGV)"
    elif [ "${rc}" = "0" ]; then
        verdict="FAIL(no harness summary)"
    else
        verdict="FAIL(rc=${rc})"
    fi

    if [ "${verdict}" = "PASS" ] || [ "${verdict#PASS(partial}" != "${verdict}" ]; then
        :
    else
        FAILED=$((FAILED + 1))
        FAIL_NAMES+=("${name}")
    fi

    if [ -n "${cases}" ]; then
        say "${name}: ${verdict} (${cases} cases)"
    else
        say "${name}: ${verdict}"
    fi
    log "[${verdict}] ${name} rc=${rc}"

    if [ "${VERBOSE}" -eq 1 ]; then
        sed 's/^/   | /' "${out}"
        sed 's/^/   ! /' "${err}"
    elif [ "${verdict}" != "PASS" ] && [ "${verdict#PASS(partial}" = "${verdict}" ]; then
        sed 's/^/   ! /' "${err}" | head -5 | while IFS= read -r l; do say "${l}"; done
        grep -E '^\[  FAILED  \]|FAILED|error' "${out}" 2>/dev/null | head -5 \
            | while IFS= read -r l; do say "   > ${l}"; done
    fi
done

# Tests declared SKIP in the manifest are reported, not silently dropped.
if [ -f "${EXPECT_FILE}" ]; then
    for idx in "${!EXPECT_PATTERNS[@]}"; do
        [ "${EXPECT_KINDS[$idx]}" = "SKIP" ] || continue
        say "${EXPECT_PATTERNS[$idx]}: SKIP (see ${EXPECT_FILE##*/})"
        log "[SKIP] ${EXPECT_LINES[$idx]}"
        SKIPPED=$((SKIPPED + 1))
    done
fi

say ""
say "----- summary -----"
say "tests   : ${TOTAL}"
say "passed  : ${PASSED}"
say "skipped : ${SKIPPED}"
say "failed  : ${FAILED}"
say "cases   : ${CASES}"
say "backend : ${FORCE_BACKEND:-auto}"
say "endian  : big (s390x)"

if [ "${FAILED}" -ne 0 ]; then
    say "RESULT: FAIL"
    exit 1
fi

say "RESULT: PASS"
exit 0
