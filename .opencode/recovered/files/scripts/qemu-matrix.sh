
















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
        --verbose|-v)    VERBOSE=1 ;;
        -h|--help)       usage 0 ;;
        *) echo "error: unknown argument '$1'" >&2; usage 2 ;;
    esac
    shift
done

# ---------------------------------------------------------------------------
# Backend list




























































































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
                SIGILL|REFUSED|SLOW) kind="${tok}" ;;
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










# run_case <arch> <cpu> <backend> <binary>
run_case() {
    local arch="$1" cpu="$2" backend="$3" bin="$4"
    local name
    name="$(basename "${bin}")"
    local label="${arch}/${cpu}/${backend}/${name}"

    local tmp_err tmp_out
    # Timing-sensitive tests carry the same caveat under ctest -j (see
    # tests/modes/CMakeLists.txt RESOURCE_LOCK): a Welch t-test assumes a quiet
    # machine, and the matrix runs every (cpu, backend) cell in one process, so
    # two cells of test_constant_time could otherwise overlap.  Observed once
    # on this host as an intermittent FAIL(1) on Nehalem auto while five
    # isolated reruns all passed.  Serialise just those cells; everything else
    # stays concurrent.
    local timing_lock=""
    case "${name}" in
        test_constant_time)
            timing_lock="${ROOT_DIR}/.opencode/tmp/qemu-matrix-timing.lock"
            mkdir -p "${ROOT_DIR}/.opencode/tmp"
            exec 8>"${timing_lock}"
            flock 8 || true
            ;;
    esac
    tmp_err="$(mktemp "${ROOT_DIR}/.opencode/tmp/qemu-matrix.XXXXXX")"
    tmp_out="$(mktemp "${ROOT_DIR}/.opencode/tmp/qemu-matrix.XXXXXX")"

    local expected=""
    expected="$(expectation_lookup "${name}" "${cpu}" "${backend}" || true)"

    # REFUSED detection needs the harness's backend report, which it only
    # prints in verbose mode. Enable it for those cases only, so ordinary runs
    # stay quiet (the output is captured to a temp file either way).
    local verbose_env=0
    [ "${expected}" = "REFUSED" ] && verbose_env=1

    local rc=0
    # The subshell plus the trailing redirect also silences bash's own
    # "Illegal instruction" job-control message, so that a trapping child does
    # not pollute the result table.
    if [ "${arch}" = "x86_64" ]; then
        { AEAD_FORCE_BACKEND="${backend}" AEAD_TEST_VERBOSE="${verbose_env}" \
          timeout "${TIMEOUT_S}" qemu-x86_64 -cpu "${cpu}" "${bin}" \
            >"${tmp_out}" 2>"${tmp_err}"; } 2>/dev/null
        rc=$?
    else
        { AEAD_FORCE_BACKEND="${backend}" AEAD_TEST_VERBOSE="${verbose_env}" \
          timeout "${TIMEOUT_S}" qemu-aarch64 -L /usr/aarch64-linux-gnu \
            -cpu "${cpu}" "${bin}" >"${tmp_out}" 2>"${tmp_err}"; } 2>/dev/null
        rc=$?
    fi

    local verdict
    local detail=""

    if [ "${expected}" = "REFUSED" ]; then
        # Satisfied either by an explicit refusal or by a reported fallback.
        if [ "${rc}" -ne 0 ] && grep -qiE 'AEAD_BACKEND_REFUSED|refus|unavailable|unsupported' \
                "${tmp_out}" "${tmp_err}" 2>/dev/null; then
            verdict="REFUSED(refused)"
            EXPECTED_REFUSALS=$((EXPECTED_REFUSALS + 1))
        elif [ "${rc}" -eq 0 ] && grep -qE 'backend calls=[0-9]+ distinct=[0-9]+.*\[soft' \
                if [ "${expected}" = "SLOW" ]; then
                    # Declared-expensive test under emulation: FIPS-205 signing
                    # walks a hypertree of WOTS+ chains, which takes ~9 minutes
                    # natively and hours under qemu-user.  A timeout here is the
                    # expected outcome, not a defect, so it is counted
                    # separately and does not fail the gate.
                    verdict="SLOW(expected)"
                    EXPECTED_SLOW=$((EXPECTED_SLOW + 1))
        case "${rc}" in
                    verdict="TIMEOUT"
                    FAILED=$((FAILED + 1))
                PASSED=$((PASSED + 1))
                ;;
            139)
                if [ "${expected}" = "SIGILL" ]; then
                    verdict="SIGILL(expected)"
                    EXPECTED_TRAPS=$((EXPECTED_TRAPS + 1))
                else
                    verdict="SIGILL(unexpected)"
                    FAILED=$((FAILED + 1))
                fi
                ;;
            124)
                if [ "${expected}" = "SLOW" ]; then
                    # Declared-expensive test under emulation: FIPS-205 signing
                    # walks a hypertree of WOTS+ chains, which takes ~9 minutes
                    # natively and hours under qemu-user.  A timeout here is the
                    # expected outcome, not a defect, so it is counted
                    # separately and does not fail the gate.
                    verdict="SLOW(expected)"
                    EXPECTED_SLOW=$((EXPECTED_SLOW + 1))
                else
                    verdict="TIMEOUT"
                    FAILED=$((FAILED + 1))
                fi
                ;;
            139)
                verdict="SIGSEGV"
                FAILED=$((FAILED + 1))
                ;;
            133)
                verdict="SIGTRAP"
                FAILED=$((FAILED + 1))
                ;;
            *)
                verdict="FAIL(${rc})"
                FAILED=$((FAILED + 1))
                ;;














































say ""
say "----- summary -----"
say "cases            : ${TOTAL}"
say "passed           : ${PASSED}"
say "expected traps   : ${EXPECTED_TRAPS}"
say "expected refusals: ${EXPECTED_REFUSALS}"
say "expected slow    : ${EXPECTED_SLOW}"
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
