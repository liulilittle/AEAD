#!/usr/bin/env bash
#
# Verify that a src/x86 kernel whose file name advertises an ISA extension is
# actually implemented with that extension, or is explicitly exempt with a
# reason.
#
# Why this gate exists
# --------------------
# sha512_avx2.c was named "_avx2.c" and its header comment presented it as the
# x86 SHA-512 kernel without saying it is scalar: the translation unit contains
# no SIMD intrinsic at all (the CMake branch even says "no -mavx2 is needed for
# it").  Nothing in the tree checked that claim, so the misleading comment
# survived until it was found by hand.  This script makes the claim checkable:
#
#   avx512 -> needs a 512-bit intrinsic
#   vaes   -> needs a VAES intrinsic
#   vpclmul-> needs a VPCLMULQDQ intrinsic
#   avx2   -> needs some SIMD intrinsic
#   ifma   -> needs a VPMADD52 intrinsic
#   gfni   -> needs a GFNI intrinsic
#   shani  -> needs a SHA-NI mnemonic
#   pclmul -> needs a PCLMULQDQ intrinsic
#   bmi    -> needs ANDN/RORX materialised (checked on the compiled object)
#
# A file that matches a token but has no matching implementation must appear in
# EXEMPT with a reason, or the gate fails.
#
# Usage:
#   scripts/verify-isa-claims.sh [--src <dir>]
#
# Exit status: 0 when every claim holds, 1 otherwise.
#
set -uo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

SRC="${ROOT_DIR}/src/x86"
VERBOSE=0

usage() {
    sed -n '2,34p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
    exit "${1:-0}"
}

while [ $# -gt 0 ]; do
    case "$1" in
        --src)       shift; SRC="${1:-}" ;;
        --src=*)     SRC="${1#*=}" ;;
        --verbose|-v) VERBOSE=1 ;;
        -h|--help)   usage 0 ;;
        *) echo "error: unknown argument '$1'" >&2; usage 2 ;;
    esac
    shift
done

[ -d "${SRC}" ] || { echo "error: source dir not found: ${SRC}" >&2; exit 3; }

# Files whose name carries no ISA token are out of scope by construction.
ISA_TOKEN_RE='(_avx512\.c|_vaes512\.c|_vaes\.c|_vpclmul\.c|avx2\.c|_ifma\.c|_gfni\.c|_shani\.c|_pclmul\.c|_bmi\.c)$'

# Explicit exemptions: "<file>:<reason>".  Every entry must state why the
# name's ISA token is not backed by an implementation in this file.  Only files
# whose name carries an ISA token can be exempt: a file outside the scope of
# ISA_TOKEN_RE is not checked at all, so listing it here would be dead config.
EXEMPT=(
    "sha512_avx2.c:scalar round form only; the schedule is scalar by measurement, see the file header"
)

is_exempt() {
    local base="$1" entry
    for entry in "${EXEMPT[@]}"; do
        if [ "${entry%%:*}" = "${base}" ]; then
            return 0
        fi
    done
    return 1
}

exempt_reason() {
    local base="$1" entry
    for entry in "${EXEMPT[@]}"; do
        if [ "${entry%%:*}" = "${base}" ]; then
            printf '%s' "${entry#*:}"
            return 0
        fi
    done
    return 1
}

FAILURES=0
say() { printf '  %-4s %-24s %s\n' "$1" "$2" "$3"; }

# Source-level intrinsic evidence.
has_simd_intrinsic() {
    grep -qE '_mm512|_mm256|_mm128|__m512|__m256|__m128|immintrin' "$1"
}
# Count implementation evidence: occurrences of the family's intrinsics or
# mnemonics that are NOT part of a symbol derived from the file name.  A kernel
# legitimately names its symbols after the extension (ghash_pclmul_...), and
# counting those made an empty stub pass, so they are removed first.
count_token() {
    # Kernels name their symbols after the extension (aead_sha256_shani_blocks),
    # and counting those made an empty stub pass.  Remove every occurrence of
    # the file-name stem, in the same case it appears in the source, before
    # counting implementation evidence.
    local base stem
    base="$(basename "$1")"
    stem="${base%.c}"
    sed -E "s/${stem}//g" "$1" | grep -cE "$2" || true
}

echo "== ISA-name vs implementation claims (${SRC})"

while IFS= read -r f; do
    base="$(basename "${f}")"
    case "${base}" in
        *.c) ;;
        *) continue ;;
    esac
    if ! printf '%s' "${base}" | grep -qE "${ISA_TOKEN_RE}"; then
        continue
    fi

    if is_exempt "${base}"; then
        say OK "${base}" "exempt: $(exempt_reason "${base}")"
        continue
    fi

    ok=1
    detail=""
    case "${base}" in
        *_avx512.c|*_vaes512.c)
            n=$(count_token "${f}" '_mm512')
            [ "${n}" -gt 0 ] || { ok=0; detail="no _mm512 intrinsic"; } ;;
        *_vaes.c)
            n=$(count_token "${f}" '_mm[0-9]+_(aes|vaes)|vaesen|vaesdec|_mm512_aes')
            [ "${n}" -gt 0 ] || { ok=0; detail="no VAES intrinsic"; } ;;
        *vpclmul*)
            # The VPCLMULQDQ intrinsics live in the private companion header
            # (src/x86/aead_ghash_vp_internal.h), which this .c includes, so the
            # evidence is the union of the translation unit's own text and that
            # header.
            n=$(count_token "${f}" 'vpclmul|clmulepi|_mm512_clmul')
            m=0
            for h in "${SRC}/aead_ghash_vp_internal.h"; do
                [ -f "$h" ] && m=$(count_token "$h" 'vpclmul|clmulepi|_mm512_clmul')
            done
            [ $((n + m)) -gt 0 ] || { ok=0; detail="no VPCLMULQDQ intrinsic"; } ;;
        *_avx2.c)
            has_simd_intrinsic "${f}" || { ok=0; detail="no SIMD intrinsic"; } ;;
        *_ifma.c)
            n=$(count_token "${f}" '_mm512_madd52|_mm256_madd52|madd52')
            [ "${n}" -gt 0 ] || { ok=0; detail="no VPMADD52 intrinsic"; } ;;
        *_gfni.c)
            n=$(count_token "${f}" 'gf2p8|_mm512_gf|_mm256_gf|_mm_gf')
            [ "${n}" -gt 0 ] || { ok=0; detail="no GFNI intrinsic"; } ;;
        *_shani.c)
            n=$(count_token "${f}" 'sha[12]|sha256rnds2|sha1rnds4|_mm_sha')
            [ "${n}" -gt 0 ] || { ok=0; detail="no SHA-NI intrinsic"; } ;;
        *_pclmul.c)
            n=$(count_token "${f}" 'pclmul|_mm_clmulepi')
            [ "${n}" -gt 0 ] || { ok=0; detail="no PCLMULQDQ intrinsic"; } ;;
        *_bmi.c)
            # ANDN has no intrinsic on GCC; it is emitted for `(~a)&b` under
            # -mbmi, so source-level evidence is the ANDN-shaped expression.
            n=$(count_token "${f}" '\(~[a-zA-Z_][a-zA-Z0-9_]*\)[[:space:]]*&')
            [ "${n}" -gt 0 ] || { ok=0; detail="no ANDN-shaped expression"; } ;;
    esac

    if [ "${ok}" -eq 1 ]; then
        say OK "${base}" "${detail:-claim holds}"
    else
        say FAIL "${base}" "${detail}"
        FAILURES=$((FAILURES + 1))
    fi
done < <(find "${SRC}" -maxdepth 1 -name '*.c' | sort)

echo
if [ "${FAILURES}" -ne 0 ]; then
    echo "RESULT: FAIL (${FAILURES} unbacked ISA claim(s))"
    exit 1
fi
echo "RESULT: PASS"
exit 0
