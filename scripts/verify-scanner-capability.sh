#!/usr/bin/env bash
#
# Scanner capability proof (positive control).
#
# Why this exists
# ---------------
# scripts/qemu-verify-backend.sh reports "HITS: 0" for the library. That number
# is only meaningful if the same detection logic is known to flag a binary that
# is GUARANTEED to contain the instructions. Without this control, "0 hits"
# could simply mean "the scanner is broken".
#
# What it does
# ------------
#   1. Builds a positive control containing AES-NI, PCLMULQDQ, VAES, GFNI and
#      AVX-512 instructions (all five families the scanner must catch).
#   2. STATIC check: objdump the control and apply the exact patterns from
#      scripts/isa-patterns.sh. Every required family must be found, and the
#      union pattern must produce > 0 hits.
#   3. DYNAMIC check: run the control under `qemu-x86_64 -cpu max -d in_asm`,
#      extract the translated instruction bytes with
#      scripts/qemu_inasm_bytes.py, disassemble them with objdump and apply the
#      same patterns. This validates the whole dynamic pipeline, not just grep.
#   4. NEGATIVE control: apply the patterns to the library smoke binary and
#      require 0 hits, so the control also proves the scanner is not simply
#      matching everything.
#
# Exit status: 0 when the scanner is proven capable, 1 when it is not.
#
# Usage:
#   scripts/verify-scanner-capability.sh [--work <dir>] [--binary <lib-test>]
#                                        [--keep]
#
set -uo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

# shellcheck source=/dev/null
. "${SCRIPT_DIR}/isa-patterns.sh"

WORK="${ROOT_DIR}/build/scanner-capability"
NEG_BINARY="${ROOT_DIR}/build/wsl-release-native/tests/smoke/test_smoke"
KEEP=0

usage() {
    sed -n '2,36p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
    exit "${1:-0}"
}

while [ $# -gt 0 ]; do
    case "$1" in
        --work)     shift; WORK="${1:-}" ;;
        --work=*)   WORK="${1#*=}" ;;
        --binary)   shift; NEG_BINARY="${1:-}" ;;
        --binary=*) NEG_BINARY="${1#*=}" ;;
        --keep)     KEEP=1 ;;
        -h|--help)  usage 0 ;;
        *) echo "error: unknown argument '$1'" >&2; usage 2 ;;
    esac
    shift
done

command -v gcc >/dev/null 2>&1 || { echo "error: gcc not found" >&2; exit 3; }
command -v objdump >/dev/null 2>&1 || { echo "error: objdump not found" >&2; exit 3; }
command -v qemu-x86_64 >/dev/null 2>&1 || { echo "error: qemu-x86_64 not found" >&2; exit 3; }

mkdir -p "${WORK}"

FAILURES=0
fail() { printf '  FAIL  %s\n' "$1"; FAILURES=$((FAILURES + 1)); }
ok()   { printf '  OK    %s\n' "$1"; }

echo "== scanner capability check (positive control)"
echo "   work dir: ${WORK}"
echo

# ---------------------------------------------------------------------------
# 1. Build the positive controls
#
# Two binaries are needed because QEMU's TCG does not implement every family:
#   positive_control_full.c    -- all five families; used for the STATIC scan
#                                 only (AVX-512/GFNI/VPCLMULQDQ trap under TCG)
#   positive_control_dynamic.c -- the families TCG does implement (AES-NI,
#                                 PCLMULQDQ, VAES on ymm); used for the DYNAMIC
#                                 pipeline check
# ---------------------------------------------------------------------------
PC_SRC="${WORK}/positive_control_full.c"
PC_BIN="${WORK}/positive_control_full"
PC_DYN_SRC="${WORK}/positive_control_dynamic.c"
PC_DYN_BIN="${WORK}/positive_control_dynamic"

cat > "${PC_SRC}" <<'EOF'
/*
 * Static positive control: contains every instruction family the scanner must
 * detect. Compiled with explicit ISA flags so the code cannot be optimised
 * away into baseline instructions.
 */
#include <immintrin.h>
#include <stdio.h>

__attribute__((noinline)) static __m128i pc_aesni(__m128i a, __m128i k)
{
    a = _mm_aesenc_si128(a, k);
    a = _mm_aesenclast_si128(a, k);
    return a;
}

__attribute__((noinline)) static __m128i pc_pclmul(__m128i a, __m128i b)
{
    return _mm_clmulepi64_si128(a, b, 0x00);
}

__attribute__((noinline)) static __m256i pc_vaes(__m256i a, __m256i k)
{
    return _mm256_aesenc_epi128(a, k);
}

__attribute__((noinline)) static __m512i pc_vaes512(__m512i a, __m512i k)
{
    return _mm512_aesenc_epi128(a, k);
}

__attribute__((noinline)) static __m512i pc_gfni(__m512i a, __m512i m)
{
    return _mm512_gf2p8affine_epi64_epi8(a, m, 0);
}

__attribute__((noinline)) static __m512i pc_vpclmul(__m512i a, __m512i b)
{
    return _mm512_clmulepi64_epi128(a, b, 0x00);
}

int main(void)
{
    __m128i a = _mm_set1_epi8(1);
    __m128i k = _mm_set1_epi8(2);
    __m256i b, bk;
    __m512i c, ck;
    volatile int sink;

    a = pc_aesni(a, k);
    a = pc_pclmul(a, k);

    b = _mm256_set1_epi8(3);
    bk = _mm256_set1_epi8(4);
    b = pc_vaes(b, bk);

    c = _mm512_set1_epi8(5);
    ck = _mm512_set1_epi8(6);
    c = pc_vaes512(c, ck);
    c = pc_gfni(c, ck);
    c = pc_vpclmul(c, ck);

    sink = _mm_cvtsi128_si32(a) + _mm256_extract_epi32(b, 0) +
           _mm512_cvtsi512_si32(c);
    printf("%d\n", sink);
    return 0;
}
EOF

cat > "${PC_DYN_SRC}" <<'EOF'
/*
 * Dynamic positive control: only the families QEMU's TCG implements
 * (AES-NI, PCLMULQDQ, VAES on xmm/ymm). Running this under
 * `qemu-x86_64 -cpu max -d in_asm` exercises the full
 * in_asm -> bytes -> objdump -> grep pipeline.
 */
#include <immintrin.h>
#include <stdio.h>

__attribute__((noinline)) static __m128i pc_aesni(__m128i a, __m128i k)
{
    a = _mm_aesenc_si128(a, k);
    a = _mm_aesenclast_si128(a, k);
    return a;
}

__attribute__((noinline)) static __m128i pc_pclmul(__m128i a, __m128i b)
{
    return _mm_clmulepi64_si128(a, b, 0x11);
}

__attribute__((noinline)) static __m256i pc_vaes(__m256i a, __m256i k)
{
    return _mm256_aesenc_epi128(a, k);
}

int main(void)
{
    __m128i a = _mm_set1_epi8(1);
    __m128i k = _mm_set1_epi8(2);
    __m256i b, bk;
    volatile int sink;

    a = pc_aesni(a, k);
    a = pc_pclmul(a, k);

    b = _mm256_set1_epi8(3);
    bk = _mm256_set1_epi8(4);
    b = pc_vaes(b, bk);

    sink = _mm_cvtsi128_si32(a) + _mm256_extract_epi32(b, 0);
    printf("%d\n", sink);
    return 0;
}
EOF

echo "-- step 1: build the positive controls"
if ! gcc -O2 -std=c99 -maes -mpclmul -msse4.1 -mavx2 -mvaes -mvpclmulqdq \
        -mavx512f -mavx512vl -mavx512bw -mgfni \
        -o "${PC_BIN}" "${PC_SRC}" > "${WORK}/build.log" 2>&1; then
    sed 's/^/     ! /' "${WORK}/build.log" | head -20
    echo
    echo "RESULT: FAIL -- static positive control did not compile"
    exit 1
fi
ok "static control built: ${PC_BIN}"

if ! gcc -O2 -std=c99 -maes -mpclmul -msse4.1 -mavx2 -mvaes \
        -o "${PC_DYN_BIN}" "${PC_DYN_SRC}" > "${WORK}/build-dynamic.log" 2>&1; then
    sed 's/^/     ! /' "${WORK}/build-dynamic.log" | head -20
    echo
    echo "RESULT: FAIL -- dynamic positive control did not compile"
    exit 1
fi
ok "dynamic control built: ${PC_DYN_BIN}"

# ---------------------------------------------------------------------------
# 2. Static check
# ---------------------------------------------------------------------------
echo
echo "-- step 2: STATIC scan of the full positive control (all five families)"
objdump -d "${PC_BIN}" > "${WORK}/positive_control_full.objdump.txt" 2>&1
crypto_hits=$(grep -cE "${AEAD_ISA_CRYPTO_PATTERN}" "${WORK}/positive_control_full.objdump.txt" || true)
vector_hits=$(grep -cE "${AEAD_ISA_VECTOR_PATTERN}" "${WORK}/positive_control_full.objdump.txt" || true)
union_hits=$(grep -cE "${AEAD_ISA_PATTERN}" "${WORK}/positive_control_full.objdump.txt" || true)

printf '  crypto-family hits : %s\n' "${crypto_hits}"
printf '  wide-vector hits   : %s\n' "${vector_hits}"
printf '  union hits         : %s\n' "${union_hits}"

if [ "${union_hits}" -gt 0 ]; then
    ok "scanner flagged the positive control (${union_hits} line(s))"
else
    fail "scanner produced 0 hits on a guaranteed-AES/AVX binary -- SCANNER IS BROKEN"
fi

# Every required family must be visible, otherwise the pattern list has a gap.
for entry in "${AEAD_ISA_REQUIRED_FAMILIES[@]}"; do
    label="${entry%%:*}"
    regex="${entry#*:}"
    n=$(grep -cE "${regex}" "${WORK}/positive_control_full.objdump.txt" || true)
    if [ "${n}" -gt 0 ]; then
        ok "family '${label}' detected (${n} line(s))"
    else
        fail "family '${label}' NOT detected -- pattern list has a gap"
    fi
done

echo
echo "  sample hits:"
grep -nE "${AEAD_ISA_PATTERN}" "${WORK}/positive_control_full.objdump.txt" | head -12 | sed 's/^/     /'

# ---------------------------------------------------------------------------
# 3. Dynamic pipeline check
#
# Only the families TCG implements are exercised here (see
# AEAD_ISA_DYNAMIC_FAMILIES in scripts/isa-patterns.sh): QEMU 8.2's `-cpu max`
# does not implement AVX-512/VPCLMULQDQ/GFNI, so executing them raises SIGILL.
# The static scan above is what covers those.
# ---------------------------------------------------------------------------
echo
echo "-- step 3: DYNAMIC scan of translated blocks (-d in_asm) on -cpu max"
ASM_LOG="${WORK}/positive_control_dynamic.in_asm.log"
BLOB="${WORK}/positive_control_dynamic.in_asm.bin"
DIS="${WORK}/positive_control_dynamic.in_asm.objdump.txt"

{ timeout 120 qemu-x86_64 -cpu max -d in_asm -D "${ASM_LOG}" "${PC_DYN_BIN}" \
    > "${WORK}/positive_control_dynamic.stdout.log" 2> "${WORK}/positive_control_dynamic.stderr.log"; } 2>/dev/null
rc=$?
echo "   run exit status: ${rc}"
if [ "${rc}" -ne 0 ]; then
    sed 's/^/     ! /' "${WORK}/positive_control_dynamic.stderr.log" | head -10
    fail "dynamic control did not run under -cpu max (rc=${rc})"
else
    if python3 "${SCRIPT_DIR}/qemu_inasm_bytes.py" "${ASM_LOG}" "${BLOB}" \
            2> "${WORK}/extract.log"; then
        echo "   $(cat "${WORK}/extract.log")"
        objdump -D -b binary -m i386:x86-64 "${BLOB}" > "${DIS}" 2>&1
        dyn_crypto=$(grep -cE "${AEAD_ISA_CRYPTO_PATTERN}" "${DIS}" || true)
        dyn_union=$(grep -cE "${AEAD_ISA_PATTERN}" "${DIS}" || true)
        printf '   dynamic crypto hits: %s\n' "${dyn_crypto}"
        printf '   dynamic union hits : %s\n' "${dyn_union}"
        if [ "${dyn_crypto}" -gt 0 ] && [ "${dyn_union}" -gt 0 ]; then
            ok "dynamic pipeline (in_asm -> bytes -> objdump -> grep) detects the control"
            grep -nE "${AEAD_ISA_CRYPTO_PATTERN}" "${DIS}" | head -5 | sed 's/^/     /'
        else
            fail "dynamic pipeline produced 0 crypto hits on the positive control -- PIPELINE IS BROKEN"
        fi
        for entry in "${AEAD_ISA_DYNAMIC_FAMILIES[@]}"; do
            label="${entry%%:*}"
            regex="${entry#*:}"
            n=$(grep -cE "${regex}" "${DIS}" || true)
            if [ "${n}" -gt 0 ]; then
                ok "dynamic family '${label}' detected (${n} line(s))"
            else
                fail "dynamic family '${label}' NOT detected -- pipeline gap"
            fi
        done
    else
        sed 's/^/     ! /' "${WORK}/extract.log" | head -10
        fail "could not extract instruction bytes from the positive control log"
    fi
fi

# ---------------------------------------------------------------------------
# 4. Negative control
#
# The negative control needs a binary that is KNOWN to contain no AES/AVX
# instructions.  It used to objdump `build/wsl-release-native/tests/smoke/test_smoke`,
# but that binary links the whole static library, so it necessarily contains
# every accelerated kernel (measured: 84 `aesenc`, 70 `vaesenc`, 78 `pclmul`,
# 29 `vpclmul`).  The old expectation of "0 hits" could therefore never hold,
# and the control reported FAIL on a healthy tree.
#
# What is actually needed is a control that exercises the same detection logic
# against code the compiler provably did not vectorise.  Rather than depend on
# a build configuration being portable-only (which `build/qemu-noisa` happens to
# be but `build/wsl-release-native` is not), this compiles a tiny baseline-only
# program with the ISA extensions explicitly disabled and requires 0 hits.  That
# makes the control self-contained and independent of which build trees exist.
# ---------------------------------------------------------------------------
echo
echo "-- step 4: NEGATIVE control (baseline-only binary must stay at 0)"

NEG_SRC="${WORK}/negative_control.c"
NEG_BIN="${WORK}/negative_control"
cat > "${NEG_SRC}" <<'EOF'
/*
 * Negative control: ordinary integer code, compiled with every SIMD/AES
 * extension explicitly disabled.  If the scanner reports any AES/AVX line in
 * this binary then it is matching something other than the instructions it
 * claims to detect.
 */
#include <stdint.h>
#include <stdio.h>

static uint32_t mix(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

int main(void)
{
    uint32_t acc = 1u;
    unsigned i;

    for (i = 0u; i < 1000u; i++) {
        acc = mix(acc + i);
    }
    printf("%u\n", (unsigned)acc);
    return 0;
}
EOF

if gcc -O2 -std=c99 -fno-tree-vectorize -fno-tree-slp-vectorize \
       -mno-aes -mno-pclmul -mno-avx -mno-avx2 -mno-sse2 \
       "${NEG_SRC}" -o "${NEG_BIN}" 2>"${WORK}/negative_control.build.txt"; then
    objdump -d "${NEG_BIN}" > "${WORK}/negative_control.objdump.txt" 2>&1
    neg_hits=$(grep -cE "${AEAD_ISA_PATTERN}" "${WORK}/negative_control.objdump.txt" || true)
    printf '  negative-control hits: %s (baseline-only control)\n' "${neg_hits}"
    if [ "${neg_hits}" -eq 0 ]; then
        ok "baseline-only control has no AES/AVX instructions"
    else
        fail "baseline-only control contains ${neg_hits} AES/AVX line(s) -- scanner is over-matching"
    fi
else
    fail "could not build the baseline-only negative control"
    sed -n '1,5p' "${WORK}/negative_control.build.txt" | sed 's/^/    /'
fi

# Informational: the linked test binary WILL contain accelerated kernels.  Report
# it so the number is visible rather than mistaken for a failure, and check the
# portable-only build tree if one exists.
if [ -x "${NEG_BINARY}" ]; then
    objdump -d "${NEG_BINARY}" > "${WORK}/linked_test.objdump.txt" 2>&1
    linked_hits=$(grep -cE "${AEAD_ISA_PATTERN}" "${WORK}/linked_test.objdump.txt" || true)
    printf '  (informational) %s contains %s AES/AVX line(s) -- expected, it links the whole library\n' \
        "$(basename "${NEG_BINARY}")" "${linked_hits}"
fi

echo
if [ "${FAILURES}" -ne 0 ]; then
    echo "RESULT: FAIL (${FAILURES} problem(s)) -- the scanner cannot be trusted"
    exit 1
fi

echo "RESULT: PASS -- scanner is proven capable (positive control flagged,"
echo "        every required family detected, negative control clean)"
if [ "${KEEP}" -eq 0 ]; then
    rm -f "${BLOB}"
fi
exit 0
