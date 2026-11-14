#!/usr/bin/env bash
#
# Backend-selection proof for the "no AES/AVX executed on a baseline CPU" claim.
#
# Usage:
#   scripts/qemu-verify-backend.sh [--binary <path>] [--cpu <model>]
#                                  [--log-dir <dir>] [--lib <archive>]
#                                  [--allow-isa <regex>] [--no-static]
#                                  [--positive-control]
#                                  [--allow-missing-backend-report]
#
# Defaults:
#   --binary   build/wsl-release-native/tests/smoke/test_smoke
#   --lib      build/wsl-release-native/libaead.a (when it exists)
#   --cpu      qemu64                (x86-64 baseline: no AES-NI/PCLMUL/AVX)
#   --log-dir  build/qemu-backend-verify
#
# Checks performed (all real, nothing simulated):
#
#   step 1  Execute the binary under `qemu-x86_64 -cpu qemu64` and require exit
#           status 0. A SIGILL here means an unsupported instruction was
#           executed, which is exactly the failure mode the matrix guards.
#
#   step 2a STATIC scan: disassemble the test binary and the aead archive with
#           objdump and grep the mnemonic list. This covers every instruction in
#           the library, executed or not. It answers "does our code contain AES
#           or AVX instructions at all?".
#
#   step 2b DYNAMIC scan: run again with `-d in_asm -D <log>`, extract the bytes
#           of every translated block, disassemble them and grep the same list.
#           This answers "did this particular run execute any?".
#           QEMU 8.2 in Ubuntu is built without libcapstone, so the log holds
#           raw bytes (`OBJD-T:` lines) instead of text; the extractor
#           scripts/qemu_inasm_bytes.py rebuilds a byte stream and objdump
#           decodes it. When a capstone-enabled QEMU is used, the log already
#           contains mnemonics and they are grepped directly.
#
#   step 2c SCANNER CAPABILITY (positive control): the "HITS: 0" result of
#           steps 2a/2b is only meaningful if the scanner is known to flag a
#           binary that is guaranteed to contain the instructions. With
#           --positive-control the script builds such a binary, verifies every
#           required family is detected, and requires the library binary to stay
#           at 0 hits. Without the flag a reminder is printed. The standalone
#           scripts/verify-scanner-capability.sh runs the same check and is part
#           of scripts/build-all.sh.
#
#   step 3  Backend report (HARD GATE): the library must call
#           aead_backend_report() and, when AEAD_FORCE_BACKEND=soft, report a
#           soft backend. The harness prints `backend calls=N distinct=M [...]`
#           under AEAD_TEST_VERBOSE=1.
#             - report present and contains a soft backend -> PASS
#             - report present but names a non-soft backend     -> FAIL
#             - no report at all                                -> FAIL
#           Pass --allow-missing-backend-report to downgrade the last case to a
#           loud WARNING (temporary exemption while the library hook is being
#           implemented). The default is FAIL, so this gate cannot silently rot.
#
# Limitations (read before trusting a green result):
#   * in_asm covers translated (executed) blocks only. Dead branches are
#     invisible; the static scan is what covers them. Neither proves absence of
#     timing side channels.
#   * The dynamic scan cannot see instructions in code QEMU decoded as data
#     (self-modifying or JIT-generated code). This library has none; a future
#     JIT would invalidate the check.
#   * Dynamic hits are attributed by address, not by symbol. With glibc's ifunc
#     dispatch, an AVX2 memcpy inside libc can appear on a CPU that has AVX2.
#     On -cpu qemu64 glibc's CPUID check rules those paths out, so any hit is
#     then a genuine finding.
#   * Mnemonic matching is textual. Unusual disassembly spellings can evade the
#     pattern list and a symbol name containing "aesenc" can produce a false
#     positive. Hits are printed so a human can judge them; step 2c proves the
#     patterns are capable, not that they are complete.
#   * QEMU's TCG is not a hardware model: it validates the dispatch decision
#     (no illegal instruction executed), not micro-architectural behaviour.
#   * QEMU 8.2's `-cpu max` does not implement AVX-512, VPCLMULQDQ or GFNI, so
#     those families can only be proven by the static scan; executing them under
#     qemu-user raises SIGILL.
#
set -uo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

BINARY="${ROOT_DIR}/build/wsl-release-native/tests/smoke/test_smoke"
LIB_ARCHIVE="${ROOT_DIR}/build/wsl-release-native/libaead.a"
CPU="qemu64"
LOG_DIR="${ROOT_DIR}/build/qemu-backend-verify"
ALLOW_ISA=""
DO_STATIC=1
ALLOW_MISSING_BACKEND=0
POSITIVE_CONTROL=0

usage() {
    sed -n '2,56p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
    exit "${1:-0}"
}

while [ $# -gt 0 ]; do
    case "$1" in
        --binary)     shift; BINARY="${1:-}" ;;
        --binary=*)   BINARY="${1#*=}" ;;
        --lib)        shift; LIB_ARCHIVE="${1:-}" ;;
        --lib=*)      LIB_ARCHIVE="${1#*=}" ;;
        --cpu)        shift; CPU="${1:-}" ;;
        --cpu=*)      CPU="${1#*=}" ;;
        --log-dir)    shift; LOG_DIR="${1:-}" ;;
        --log-dir=*)  LOG_DIR="${1#*=}" ;;
        --allow-isa)  shift; ALLOW_ISA="${1:-}" ;;
        --no-static)  DO_STATIC=0 ;;
        --positive-control) POSITIVE_CONTROL=1 ;;
        --allow-missing-backend-report) ALLOW_MISSING_BACKEND=1 ;;
        -h|--help)    usage 0 ;;
        *) echo "error: unknown argument '$1'" >&2; usage 2 ;;
    esac
    shift
done

FAILED=0
fail() {
    printf 'RESULT: FAIL -- %s\n' "$1"
    exit 1
}
warn() { printf '   WARNING: %s\n' "$1"; }
note() { printf '   note: %s\n' "$1"; }

command -v qemu-x86_64 >/dev/null 2>&1 ||
    fail "qemu-x86_64 not found in PATH (apt install qemu-user)"
command -v objdump >/dev/null 2>&1 ||
    fail "objdump not found in PATH (apt install binutils)"

[ -x "${BINARY}" ] ||
    fail "test binary not executable: ${BINARY}
       build it first: scripts/build-wsl.sh release native"

mkdir -p "${LOG_DIR}"
STEM="$(basename "${BINARY}")-${CPU}"
ASM_LOG="${LOG_DIR}/${STEM}.in_asm.log"
OUT_LOG="${LOG_DIR}/${STEM}.stdout.log"
ERR_LOG="${LOG_DIR}/${STEM}.stderr.log"
BIN_BLOB="${LOG_DIR}/${STEM}.in_asm.bin"
BIN_OBJDUMP="${LOG_DIR}/${STEM}.in_asm.objdump.txt"
STATIC_OBJDUMP="${LOG_DIR}/${STEM}.static.objdump.txt"

# Instruction-detection patterns live in one place so that this script and
# scripts/verify-scanner-capability.sh can never drift apart.
# shellcheck source=/dev/null
. "${SCRIPT_DIR}/isa-patterns.sh"

ISA_REGEX="${AEAD_ISA_PATTERN}"
ISA_CRYPTO_REGEX="${AEAD_ISA_CRYPTO_PATTERN}"

echo "== backend verification"
echo "   binary  : ${BINARY}"
echo "   archive : ${LIB_ARCHIVE}"
echo "   cpu     : ${CPU}"
echo "   log dir : ${LOG_DIR}"
echo

# ---------------------------------------------------------------------------
# Step 1: execute on the baseline CPU
# ---------------------------------------------------------------------------
echo "-- step 1: execute under qemu-x86_64 -cpu ${CPU}"
rm -f "${ASM_LOG}"
{ AEAD_TEST_VERBOSE=1 AEAD_FORCE_BACKEND="${AEAD_FORCE_BACKEND:-soft}" \
    timeout 300 qemu-x86_64 -cpu "${CPU}" "${BINARY}" \
    >"${OUT_LOG}" 2>"${ERR_LOG}"; } 2>/dev/null
rc=$?

if [ "${rc}" -ne 0 ]; then
    echo "   exit status: ${rc}"
    if [ "${rc}" -eq 132 ]; then
        echo "   classification: SIGILL -- an instruction unsupported by -cpu ${CPU} was executed"
    fi
    sed 's/^/     ! /' "${ERR_LOG}" | head -20
    fail "binary did not run to completion on -cpu ${CPU} (rc=${rc})"
fi
echo "   exit status: 0 (no unsupported instruction trapped)"

# ---------------------------------------------------------------------------
# Step 2a: static scan
# ---------------------------------------------------------------------------
if [ "${DO_STATIC}" -eq 1 ]; then
    echo
    echo "-- step 2a: STATIC disassembly scan (all code, executed or not)"

    STATIC_TARGETS=("${BINARY}")
    if [ -f "${LIB_ARCHIVE}" ]; then
        STATIC_TARGETS+=("${LIB_ARCHIVE}")
    else
        warn "archive not found (${LIB_ARCHIVE}); scanning the test binary only"
    fi

    : > "${STATIC_OBJDUMP}"
    for t in "${STATIC_TARGETS[@]}"; do
        echo "   scanning: ${t}"
        objdump -d "${t}" >> "${STATIC_OBJDUMP}" 2>>"${STATIC_OBJDUMP}" || true
    done

    if grep -nE "${ISA_REGEX}" "${STATIC_OBJDUMP}" > "${LOG_DIR}/${STEM}.static-hits.txt"; then
        n=$(wc -l < "${LOG_DIR}/${STEM}.static-hits.txt")
        echo "   HITS: ${n}"
        head -20 "${LOG_DIR}/${STEM}.static-hits.txt" | sed 's/^/     /'
        if [ -n "${ALLOW_ISA}" ]; then
            grep -vE "${ALLOW_ISA}" "${LOG_DIR}/${STEM}.static-hits.txt" \
                > "${LOG_DIR}/${STEM}.static-hits.filtered.txt" || true
            r=$(wc -l < "${LOG_DIR}/${STEM}.static-hits.filtered.txt")
            echo "   after --allow-isa filter: ${r} hit(s)"
            if [ "${r}" -gt 0 ]; then
                head -20 "${LOG_DIR}/${STEM}.static-hits.filtered.txt" | sed 's/^/     /'
                fail "${r} AES/AVX instruction(s) present in the library objects"
            fi
        else
            fail "${n} AES/AVX instruction(s) present in the library objects (static)"
        fi
    else
        echo "   HITS: 0 (no AES/PCLMUL/GFNI/SHA/AVX mnemonic or ymm/zmm register)"
    fi
fi

# ---------------------------------------------------------------------------
# Step 2b: dynamic scan
# ---------------------------------------------------------------------------
echo
echo "-- step 2b: DYNAMIC scan of translated blocks (-d in_asm)"

{ timeout 300 qemu-x86_64 -cpu "${CPU}" -d in_asm -D "${ASM_LOG}" "${BINARY}" \
    >/dev/null 2>"${ERR_LOG}.dyn"; } 2>/dev/null
rc=$?
if [ "${rc}" -ne 0 ]; then
    echo "   exit status: ${rc}"
    fail "tracing run failed on -cpu ${CPU} (rc=${rc})"
fi
if [ ! -s "${ASM_LOG}" ]; then
    fail "QEMU produced no translation log at ${ASM_LOG}"
fi

log_lines=$(wc -l < "${ASM_LOG}")
echo "   translation log: ${log_lines} line(s)"

DYN_HITS_FILE="${LOG_DIR}/${STEM}.dyn-hits.txt"
: > "${DYN_HITS_FILE}"

if grep -q 'OBJD-T:' "${ASM_LOG}"; then
    # Raw-bytes log (QEMU built without capstone): rebuild and disassemble.
    echo "   log format: raw instruction bytes (QEMU without capstone)"
    if ! python3 "${SCRIPT_DIR}/qemu_inasm_bytes.py" "${ASM_LOG}" "${BIN_BLOB}" \
            2>"${LOG_DIR}/${STEM}.extract.log"; then
        cat "${LOG_DIR}/${STEM}.extract.log" | sed 's/^/     ! /'
        fail "could not extract instruction bytes from ${ASM_LOG}"
    fi
    echo "   extracted: $(cat "${LOG_DIR}/${STEM}.extract.log")"
    objdump -D -b binary -m i386:x86-64 "${BIN_BLOB}" > "${BIN_OBJDUMP}" 2>&1
    grep -nE "${ISA_REGEX}" "${BIN_OBJDUMP}" > "${DYN_HITS_FILE}" || true
    echo "   disassembly: ${BIN_OBJDUMP} ($(wc -l < "${BIN_OBJDUMP}") line(s))"
else
    # Capstone-enabled QEMU: the log already contains mnemonics.
    echo "   log format: textual disassembly (QEMU with capstone)"
    grep -nE "${ISA_REGEX}" "${ASM_LOG}" > "${DYN_HITS_FILE}" || true
fi

dyn_hits=$(wc -l < "${DYN_HITS_FILE}")
if [ "${dyn_hits}" -gt 0 ]; then
    echo "   HITS: ${dyn_hits}"
    echo "   first hits (file:line:disassembly):"
    head -20 "${DYN_HITS_FILE}" | sed 's/^/     /'
    if [ -n "${ALLOW_ISA}" ]; then
        grep -vE "${ALLOW_ISA}" "${DYN_HITS_FILE}" \
            > "${LOG_DIR}/${STEM}.dyn-hits.filtered.txt" || true
        r=$(wc -l < "${LOG_DIR}/${STEM}.dyn-hits.filtered.txt")
        echo "   after --allow-isa filter: ${r} hit(s)"
        if [ "${r}" -gt 0 ]; then
            head -20 "${LOG_DIR}/${STEM}.dyn-hits.filtered.txt" | sed 's/^/     /'
            fail "${r} unexpected ISA instruction(s) executed on ${CPU}"
        fi
        echo "   all hits matched --allow-isa '${ALLOW_ISA}'"
    else
        echo "   hint: inspect the addresses; pass --allow-isa '<regex>' when a"
        echo "         hit comes from libc's ifunc memcpy rather than the library."
        fail "${dyn_hits} ISA instruction(s) executed on ${CPU}; see ${DYN_HITS_FILE}"
    fi
else
    echo "   HITS: 0 (no AES/PCLMUL/GFNI/SHA/AVX mnemonic in any executed block)"
fi

# ---------------------------------------------------------------------------
# Step 2c: scanner capability (positive control)
# ---------------------------------------------------------------------------
echo
if [ "${POSITIVE_CONTROL}" -eq 1 ]; then
    echo "-- step 2c: SCANNER CAPABILITY (positive control)"
    if bash "${SCRIPT_DIR}/verify-scanner-capability.sh" \
            --binary "${BINARY}" --work "${LOG_DIR}/scanner-capability" \
            2>&1 | tee "${LOG_DIR}/${STEM}.scanner-capability.log" \
            | sed 's/^/   /'; then
        echo "   scanner proven capable"
    else
        fail "scanner capability check failed -- 'HITS: 0' above cannot be trusted"
    fi
else
    echo "-- step 2c: SCANNER CAPABILITY (skipped)"
    note "pass --positive-control (or run scripts/verify-scanner-capability.sh)"
    note "to prove the scanner can detect AES/AVX at all; build-all.sh does this."
fi

# ---------------------------------------------------------------------------
# Step 3: backend report (hard gate)
# ---------------------------------------------------------------------------
echo
echo "-- step 3: backend report from the library (weak hook, HARD GATE)"

FORCED="${AEAD_FORCE_BACKEND:-soft}"
backend_line="$(grep -m1 -o 'backend calls=[0-9]* distinct=[0-9]*.*' "${OUT_LOG}" 2>/dev/null || true)"
backend_hard_fail=0

if [ -n "${backend_line}" ]; then
    echo "   harness says: ${backend_line}"
    case "${backend_line}" in
        *"[soft]"*|*"[soft-c]"*|*"[portable]"*)
            echo "   PASS: soft backend confirmed by the library"
            ;;
        *)
            if [ "${FORCED}" = "soft" ]; then
                echo "   AEAD_FORCE_BACKEND=soft but the library reported no soft backend"
                backend_hard_fail=1
            else
                echo "   note: AEAD_FORCE_BACKEND=${FORCED}; a non-soft report is allowed"
            fi
            ;;
    esac
else
    echo "   no 'backend calls=' line in the output"
    echo "   -> the library does not call aead_backend_report() (or not under"
    echo "      AEAD_TESTING), so the backend choice is unverified."
    backend_hard_fail=1
fi

if [ "${backend_hard_fail}" -eq 1 ]; then
    if [ "${ALLOW_MISSING_BACKEND}" -eq 1 ]; then
        echo
        echo "   *****************************************************************"
        echo "   * EXEMPTION ACTIVE: --allow-missing-backend-report was passed. *"
        echo "   * The backend gate did NOT pass; it was explicitly waived.     *"
        echo "   * Remove this flag once the library reports its backend.       *"
        echo "   *****************************************************************"
        echo "   WARNING: backend selection is UNVERIFIED for this run"
    else
        fail "backend gate: AEAD_FORCE_BACKEND=${FORCED} but no matching soft backend was reported (pass --allow-missing-backend-report to waive temporarily)"
    fi
fi

echo
echo "RESULT: PASS"
echo "  - ran on -cpu ${CPU} without trapping (step 1)"
if [ "${DO_STATIC}" -eq 1 ]; then
    echo "  - no AES/PCLMUL/AVX instruction in the static disassembly (step 2a)"
fi
echo "  - no AES/PCLMUL/AVX instruction in the executed blocks (step 2b)"
if [ "${POSITIVE_CONTROL}" -eq 1 ]; then
    echo "  - scanner proven capable by the positive control (step 2c)"
else
    echo "  - scanner capability NOT proven in this run (step 2c skipped)"
fi
if [ "${backend_hard_fail}" -eq 1 ]; then
    echo "  - backend gate WAIVED by --allow-missing-backend-report (step 3)"
else
    echo "  - backend gate passed: ${backend_line}"
fi
echo
echo "Caveats: see the header of scripts/qemu-verify-backend.sh"
echo "  (in_asm covers executed blocks only; static scan covers code presence;"
echo "   textual matching; TCG is not silicon; no timing-side-channel claim)."
exit 0
