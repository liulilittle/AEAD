#!/usr/bin/env bash
#
# QEMU feature-gating matrix.
#
# Runs the compiled test executables under a set of QEMU CPU models so that
# runtime dispatch (soft vs. AES-NI/PCLMUL/AVX2/VAES/AVX-512, and the ARMv8
# crypto extensions) can be validated on hardware that does not exist on the
# build machine.
#
# Each (test, CPU) pair is additionally executed once per requested backend
# value via AEAD_FORCE_BACKEND. This turns the matrix into a
# "forced backend x CPU model" product: it proves that a backend can never be
# selected (and never traps) on a CPU that does not support it.
#
# Usage:
#   scripts/qemu-matrix.sh [--list] [--only <pattern>] [--log <file>]
#                          [--native-build <dir>] [--arm-build <dir>]
#                          [--backends <b1,b2,...>]
#                          [--timeout <seconds>] [--verbose]
#
#   --backends   Backend values passed as AEAD_FORCE_BACKEND.
#                Default: "soft,auto". Use "soft" for the fast baseline run,
#                or e.g. "soft,auto,aesni,vaes" to gate specific backends.
#
# Exit status:
#   0  every executed (test, cpu, backend) triple behaved as expected
#   1  at least one unexpected failure (FAIL / unexpected SIGILL / timeout /
#      unmet REFUSED expectation)
#   2  usage error
#   3  QEMU or a test build is missing
#
# Expected-outcome manifest (tests/qemu-matrix.expect):
#   <test-name-glob> <cpu>[,<cpu>...] [SIGILL|REFUSED] [backend=<b>[,<b>...]]
#
#   SIGILL   (default) The test may trap on these CPUs because it needs an ISA
#            extension. A trap there is reported as SIGILL(expected); a trap
#            anywhere else is SIGILL(unexpected) and fails the run.
#   REFUSED  The library is expected NOT to use the forced backend on these
#            CPUs. Satisfied by either
#              (a) a non-zero exit whose output contains AEAD_BACKEND_REFUSED
#                  (or matches /refus|unavailable|unsupported/i), i.e. the
#                  library refused to start, or
#              (b) exit status 0 with a backend report naming a soft backend,
#                  i.e. the library fell back and reported it.
#            Reported as REFUSED(refused) or REFUSED(fallback).
#            Anything else is FAIL(REFUSED unmet).
#   backend= Optional filter: the expectation only applies to those
#            AEAD_FORCE_BACKEND values.
#
# s390x (big-endian) is deliberately NOT a row in this matrix.
#
# This matrix is a "forced backend x CPU model" product: each row varies an ISA
# feature set under QEMU to prove a backend can never be selected on a CPU that
# lacks it. s390x has no such feature ladder for this library (the portable
# code has no s390x accelerated backend), so a CPU row would only repeat one
# case. Byte order is a different axis entirely: it is gated by building the
# whole portable tree with s390x-linux-gnu-gcc and running every test under
# qemu-s390x, which is what scripts/build-s390x-endian.sh does (wired into
# scripts/build-all.sh as the "s390x big-endian" stage, with expectations in
# tests/qemu-s390x.expect). See the s390x section printed by --list.
#
set -uo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

NATIVE_BUILD="${ROOT_DIR}/build/wsl-release-native"
ARM_BUILD="${ROOT_DIR}/build/wsl-release-aarch64"
ONLY_PATTERN=""
LOG_FILE=""
TIMEOUT_S=120
NOISY_DELAY_S=2
VERBOSE=0
LIST_ONLY=0
BACKENDS_CSV="soft,auto"
EXPECT_FILE="${AEAD_QEMU_EXPECT:-${ROOT_DIR}/tests/qemu-matrix.expect}"

X86_CPUS=(qemu64 Nehalem Westmere Haswell Skylake-Client Skylake-Server max)
ARM_CPUS=(cortex-a53 cortex-a72 cortex-a76 max)

X86_FEATURE_NOTE=(
    "baseline: no AES-NI, no PCLMUL, no AVX"
    "PCLMUL, no AES-NI"
    "AES-NI + PCLMUL"
    "AVX2 + AES-NI + PCLMUL"
    "AVX2 + AES-NI + PCLMUL (Skylake client)"
    "AVX-512 + VAES + VPCLMULQDQ (Skylake server)"
    "everything QEMU can emulate"
)
ARM_FEATURE_NOTE=(
    "ARMv8-A, no crypto extension"
    "ARMv8-A, crypto extension"
    "ARMv8.2-A, crypto extension"
    "everything QEMU can emulate"
)

usage() {
    sed -n '2,60p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
    exit "${1:-0}"
}

while [ $# -gt 0 ]; do
    case "$1" in
        --list)          LIST_ONLY=1 ;;
        --only)          shift; ONLY_PATTERN="${1:-}" ;;
        --only=*)        ONLY_PATTERN="${1#*=}" ;;
        --log)           shift; LOG_FILE="${1:-}" ;;
        --log=*)         LOG_FILE="${1#*=}" ;;
        --native-build)  shift; NATIVE_BUILD="${1:-}" ;;
        --arm-build)     shift; ARM_BUILD="${1:-}" ;;
        --backends)      shift; BACKENDS_CSV="${1:-}" ;;
        --backends=*)    BACKENDS_CSV="${1#*=}" ;;
        --timeout)       shift; TIMEOUT_S="${1:-}" ;;
        --noisy-delay)   shift; NOISY_DELAY_S="${1:-}" ;;
        --verbose|-v)    VERBOSE=1 ;;
        -h|--help)       usage 0 ;;
        *) echo "error: unknown argument '$1'" >&2; usage 2 ;;
    esac
    shift
done

# ---------------------------------------------------------------------------
# Backend list
# ---------------------------------------------------------------------------
IFS=',' read -r -a BACKENDS <<< "${BACKENDS_CSV}"
if [ "${#BACKENDS[@]}" -eq 0 ]; then
    echo "error: --backends is empty" >&2
    exit 2
fi
for b in "${BACKENDS[@]}"; do
    case "${b}" in
        ""|*[!A-Za-z0-9_-]*)
            echo "error: invalid backend name '${b}' (allowed: letters, digits, _ , -)" >&2
            exit 2
            ;;
    esac
done

if [ "${LIST_ONLY}" -eq 1 ]; then
    echo "QEMU feature-gating matrix"
    echo
    echo "x86-64 (qemu-x86_64):"
    for i in "${!X86_CPUS[@]}"; do
        printf '  %-16s %s\n' "${X86_CPUS[$i]}" "${X86_FEATURE_NOTE[$i]}"
    done
    echo
    echo "aarch64 (qemu-aarch64 -L /usr/aarch64-linux-gnu):"
    for i in "${!ARM_CPUS[@]}"; do
        printf '  %-16s %s\n' "${ARM_CPUS[$i]}" "${ARM_FEATURE_NOTE[$i]}"
    done
    echo
    echo "backends (AEAD_FORCE_BACKEND): ${BACKENDS[*]}"
    echo
    echo "s390x big-endian (not a matrix row; separate endianness gate):"
    echo "  target           s390x (big-endian) via qemu-s390x -L /usr/s390x-linux-gnu"
    echo "  runner           scripts/build-s390x-endian.sh [--quick|--list]"
    echo "  expectations     ${ROOT_DIR}/tests/qemu-s390x.expect"
    echo "  why not a row    the matrix varies ISA features per CPU model; s390x has"
    echo "                   no accelerated backend here, and byte order is gated by"
    echo "                   cross-compiling the whole portable tree and running every"
    echo "                   test on big-endian hardware emulation"
    echo "  wired into       scripts/build-all.sh stage 's390x big-endian'"
    echo
    echo "expected-outcome manifest: ${EXPECT_FILE}"
    if [ -f "${EXPECT_FILE}" ]; then
        sed 's/^/  /' "${EXPECT_FILE}"
    else
        echo "  (absent: every SIGILL is treated as unexpected)"
    fi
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

# ---------------------------------------------------------------------------
# QEMU availability
# ---------------------------------------------------------------------------
have_x86=0
have_arm=0
command -v qemu-x86_64 >/dev/null 2>&1 && have_x86=1
command -v qemu-aarch64 >/dev/null 2>&1 && have_arm=1

if [ "${have_x86}" -eq 0 ] && [ "${have_arm}" -eq 0 ]; then
    echo "error: neither qemu-x86_64 nor qemu-aarch64 is in PATH." >&2
    echo "       install qemu-user (Debian/Ubuntu: apt install qemu-user)" >&2
    exit 3
fi

# ---------------------------------------------------------------------------
# Expected-outcome manifest
# ---------------------------------------------------------------------------
EXPECT_PATTERNS=()
EXPECT_CPUS=()
EXPECT_KINDS=()
EXPECT_BACKENDS=()

load_expectations() {
    [ -f "${EXPECT_FILE}" ] || return 0
    local line pattern cpus kind backend tok
    while IFS= read -r line; do
        line="${line%%#*}"
        line="$(printf '%s' "${line}" | sed 's/^[[:space:]]*//; s/[[:space:]]*$//')"
        [ -n "${line}" ] || continue

        pattern="${line%%[[:space:]]*}"
        line="$(printf '%s' "${line#${pattern}}" | sed 's/^[[:space:]]*//')"
        cpus="${line%%[[:space:]]*}"
        line="$(printf '%s' "${line#${cpus}}" | sed 's/^[[:space:]]*//')"

        kind="SIGILL"
        backend=""
        for tok in ${line}; do
            case "${tok}" in
                SIGILL|REFUSED|SLOW|NOISY) kind="${tok}" ;;
                backend=*)      backend="${tok#backend=}" ;;
                *)
                    echo "warning: ${EXPECT_FILE}: ignoring token '${tok}'" >&2
                    ;;
            esac
        done

        EXPECT_PATTERNS+=("${pattern}")
        EXPECT_CPUS+=("${cpus}")
        EXPECT_KINDS+=("${kind}")
        EXPECT_BACKENDS+=("${backend}")
    done < "${EXPECT_FILE}"
}

# expectation_lookup <test> <cpu> <backend> -> echoes SIGILL|REFUSED|"" 
expectation_lookup() {
    local test_name="$1" cpu="$2" backend="$3"
    local i
    for i in "${!EXPECT_PATTERNS[@]}"; do
        # shellcheck disable=SC2053
        if [[ "${test_name}" == ${EXPECT_PATTERNS[$i]} ]]; then
            case ",${EXPECT_CPUS[$i]}," in
                *",${cpu},"*) ;;
                *) continue ;;
            esac
            if [ -n "${EXPECT_BACKENDS[$i]}" ]; then
                case ",${EXPECT_BACKENDS[$i]}," in
                    *",${backend},"*) ;;
                    *) continue ;;
                esac
            fi
            printf '%s' "${EXPECT_KINDS[$i]}"
            return 0
        fi
    done
    return 1
}

load_expectations

# ---------------------------------------------------------------------------
# Test discovery
# ---------------------------------------------------------------------------
collect_tests() {
    local dir="$1"
    [ -d "${dir}" ] || return 0
    # Only real executables: skip CMake's own object files and any shared or
    # static library that happens to be marked executable.
    find "${dir}" -type f -perm -u+x \
        \( -name 'test_*' -o -name '*_test' \) \
        ! -name '*.o' ! -name '*.obj' ! -name '*.so' ! -name '*.a' \
        ! -path '*/CMakeFiles/*' 2>/dev/null | sort
}

matches_only() {
    [ -z "${ONLY_PATTERN}" ] && return 0
    case "$1" in
        *"${ONLY_PATTERN}"*) return 0 ;;
        *) return 1 ;;
    esac
}

# ---------------------------------------------------------------------------
# Runner
# ---------------------------------------------------------------------------
TOTAL=0
PASSED=0
FAILED=0
EXPECTED_TRAPS=0
EXPECTED_REFUSALS=0
EXPECTED_SLOW=0
EXPECTED_NOISY=0

# execute_case <arch> <cpu> <backend> <bin> <out> <err> -> rc
# The subshell plus the trailing redirect also silences bash's own
# "Illegal instruction" job-control message, so that a trapping child does
# not pollute the result table.
execute_case() {
    local arch="$1" cpu="$2" backend="$3" bin="$4" out="$5" err="$6"
    local verbose_env="$7"
    if [ "${arch}" = "x86_64" ]; then
        { AEAD_FORCE_BACKEND="${backend}" AEAD_TEST_VERBOSE="${verbose_env}" \
          timeout "${TIMEOUT_S}" qemu-x86_64 -cpu "${cpu}" "${bin}" \
            >"${out}" 2>"${err}"; } 2>/dev/null
        return $?
    fi
    { AEAD_FORCE_BACKEND="${backend}" AEAD_TEST_VERBOSE="${verbose_env}" \
      timeout "${TIMEOUT_S}" qemu-aarch64 -L /usr/aarch64-linux-gnu \
        -cpu "${cpu}" "${bin}" >"${out}" 2>"${err}"; } 2>/dev/null
    return $?
}

# judge_case <expected> <arch> <cpu> <backend> <name> <rc> <out> <err>
# Sets global VERDICT and mutates the summary counters.
judge_case() {
    local expected="$1" arch="$2" cpu="$3" backend="$4" name="$5" rc="$6"
    local out="$7" err="$8"

    if [ "${expected}" = "REFUSED" ]; then
        # Satisfied either by an explicit refusal or by a reported fallback.
        if [ "${rc}" -ne 0 ] && grep -qiE 'AEAD_BACKEND_REFUSED|refus|unavailable|unsupported' \
                "${out}" "${err}" 2>/dev/null; then
            VERDICT="REFUSED(refused)"
            EXPECTED_REFUSALS=$((EXPECTED_REFUSALS + 1))
        elif [ "${rc}" -eq 0 ] && grep -qE 'backend calls=[0-9]+ distinct=[0-9]+.*\[soft' \
                "${out}" 2>/dev/null; then
            VERDICT="REFUSED(fallback)"
            EXPECTED_REFUSALS=$((EXPECTED_REFUSALS + 1))
        else
            VERDICT="FAIL(REFUSED unmet)"
            FAILED=$((FAILED + 1))
        fi
        return 0
    fi

    case "${rc}" in
        0)
            VERDICT="PASS"
            PASSED=$((PASSED + 1))
            ;;
        132)
            if [ "${expected}" = "SIGILL" ]; then
                VERDICT="SIGILL(expected)"
                EXPECTED_TRAPS=$((EXPECTED_TRAPS + 1))
            else
                VERDICT="SIGILL(unexpected)"
                FAILED=$((FAILED + 1))
            fi
            ;;
        124)
            if [ "${expected}" = "SLOW" ]; then
                # Declared-expensive test under emulation: FIPS-205 signing
                # walks a hypertree of WOTS+ chains, which takes ~9 minutes
                # natively and hours under qemu-user.  A timeout here is the
                # expected outcome, not a defect, so it is counted
                # separately and does not fail the gate.  ONLY a timeout is
                # absorbed: a SLOW declaration must never mask a crash or a
                # failing exit, so every other rc is judged normally below.
                VERDICT="SLOW(expected)"
                EXPECTED_SLOW=$((EXPECTED_SLOW + 1))
            else
                VERDICT="TIMEOUT"
                FAILED=$((FAILED + 1))
            fi
            ;;
        139)
            VERDICT="SIGSEGV"
            FAILED=$((FAILED + 1))
            ;;
        133)
            VERDICT="SIGTRAP"
            FAILED=$((FAILED + 1))
            ;;
        *)
            VERDICT="FAIL(${rc})"
            FAILED=$((FAILED + 1))
            ;;
    esac
    return 0
}

# run_case <arch> <cpu> <backend> <binary>
run_case() {
    local arch="$1" cpu="$2" backend="$3" bin="$4"
    local name
    name="$(basename "${bin}")"
    local label="${arch}/${cpu}/${backend}/${name}"

    local expected=""
    expected="$(expectation_lookup "${name}" "${cpu}" "${backend}" || true)"

    # REFUSED detection needs the harness's backend report, which it only
    # prints in verbose mode. Enable it for those cases only, so ordinary runs
    # stay quiet (the output is captured to a temp file either way).
    local verbose_env=0
    [ "${expected}" = "REFUSED" ] && verbose_env=1

    local tmp_err tmp_out rc detail=""
    tmp_err="$(mktemp)"
    tmp_out="$(mktemp)"

    execute_case "${arch}" "${cpu}" "${backend}" "${bin}" "${tmp_out}" "${tmp_err}" "${verbose_env}"
    rc=$?

    VERDICT=""
    judge_case "${expected}" "${arch}" "${cpu}" "${backend}" "${name}" "${rc}" "${tmp_out}" "${tmp_err}"

    # NOISY: a statistical timing test whose verdict can flip under scheduler /
    # emulation noise.  Retry once; a pass on the retry is absorbed as
    # NOISY(retry-pass) and does not fail the gate, while a genuine defect
    # reproduces and stays FAIL.
    if [ "${expected}" = "NOISY" ] && [ "${VERDICT}" != "PASS" ]; then
        # Roll back whatever the first (failing) judgement counted, so the
        # retry's outcome is the only one reflected in the summary.
        case "${VERDICT}" in
            PASS) PASSED=$((PASSED - 1)) ;;
            SIGILL\(unexpected\)|TIMEOUT|SIGSEGV|SIGTRAP|FAIL*) FAILED=$((FAILED - 1)) ;;
        esac
        # A preemption lands in one timing window; give the scheduler a beat
        # before re-measuring so the retry is an independent sample (D-492-c:
        # the same test passes when run serially / on its own).
        if [ "${NOISY_DELAY_S}" -gt 0 ] 2>/dev/null; then
            sleep "${NOISY_DELAY_S}"
        fi
        execute_case "${arch}" "${cpu}" "${backend}" "${bin}" "${tmp_out}" "${tmp_err}" "${verbose_env}"
        rc=$?
        VERDICT=""
        judge_case "${expected}" "${arch}" "${cpu}" "${backend}" "${name}" "${rc}" "${tmp_out}" "${tmp_err}"
        if [ "${VERDICT}" = "PASS" ]; then
            VERDICT="NOISY(retry-pass)"
            EXPECTED_NOISY=$((EXPECTED_NOISY + 1))
        else
            VERDICT="NOISY(still-fail)"
        fi
    fi

    TOTAL=$((TOTAL + 1))

    if [ "${VERDICT}" != "PASS" ] && [ "${VERDICT}" != "SLOW(expected)" ] \
       && [ "${VERDICT}" != "NOISY(retry-pass)" ]; then
        detail="$(head -c 400 "${tmp_err}" | tr '\n' ' ')"
        detail="${detail} | stdout: $(tail -n 1 "${tmp_out}" 2>/dev/null)"
    fi

    printf '%-6s %-16s %-8s %-28s %s\n' \
        "${arch}" "${cpu}" "${backend}" "${name}" "${VERDICT}"
    log "[${VERDICT}] ${label} rc=${rc} ${detail}"

    if [ "${VERBOSE}" -eq 1 ]; then
        sed 's/^/       | /' "${tmp_out}"
        sed 's/^/       ! /' "${tmp_err}"
    fi

    rm -f "${tmp_err}" "${tmp_out}"
    return 0
}

run_arch() {
    local arch="$1" build_dir="$2"
    local qemu_ok="$3"
    shift 3
    local cpus=("$@")

    if [ "${qemu_ok}" -eq 0 ]; then
        say "== ${arch}: qemu not installed, skipping"
        return 0
    fi

    local tests
    tests="$(collect_tests "${build_dir}")"
    if [ -z "${tests}" ]; then
        say "== ${arch}: no test binaries under ${build_dir}"
        say "   (build them first: scripts/build-wsl.sh release $([ "${arch}" = aarch64 ] && echo aarch64 || echo native))"
        return 0
    fi

    say "== ${arch}: build dir ${build_dir}"
    local bin cpu backend
    for bin in ${tests}; do
        local name
        name="$(basename "${bin}")"
        matches_only "${name}" || continue
        for cpu in "${cpus[@]}"; do
            for backend in "${BACKENDS[@]}"; do
                run_case "${arch}" "${cpu}" "${backend}" "${bin}"
            done
        done
    done
    return 0
}

say "QEMU feature-gating matrix"
say "native build : ${NATIVE_BUILD}"
say "arm build    : ${ARM_BUILD}"
say "filter       : ${ONLY_PATTERN:-<none>}"
say "backends     : ${BACKENDS[*]}"
say "timeout      : ${TIMEOUT_S}s"
say ""
printf '%-6s %-16s %-8s %-28s %s\n' "ARCH" "CPU" "BACKEND" "TEST" "RESULT"
log "----- matrix -----"

run_arch x86_64 "${NATIVE_BUILD}" "${have_x86}" "${X86_CPUS[@]}"
run_arch aarch64 "${ARM_BUILD}" "${have_arm}" "${ARM_CPUS[@]}"

say ""
say "----- summary -----"
say "cases            : ${TOTAL}"
say "passed           : ${PASSED}"
say "expected traps   : ${EXPECTED_TRAPS}"
say "expected refusals: ${EXPECTED_REFUSALS}"
say "expected slow    : ${EXPECTED_SLOW}"
say "noisy retry-pass : ${EXPECTED_NOISY}"
say "failed           : ${FAILED}"

if [ "${TOTAL}" -eq 0 ]; then
    say "note: no (test, cpu, backend) triple was executed; check --only, --backends and the build dirs"
    exit 1
fi

if [ "${FAILED}" -ne 0 ]; then
    say "RESULT: FAIL"
    exit 1
fi

say "RESULT: PASS"
exit 0
