#!/usr/bin/env bash
#
# SP4 instruction-mnemonic gate: every SP4 backend that advertises a hardware
# ISA must actually contain instructions from that ISA in its compiled object,
# in the quantity the current kernel needs.
#
# Why this gate exists
# --------------------
# Behaviour tests cannot see this.  Every SP4 backend falls back to the
# portable kernel when its runtime probe reports the extension absent, so an
# object that lost its vector instructions entirely still passes the whole KAT
# suite -- it just runs the portable path on every CPU.  Measured: replacing
# the LSX block kernels with calls to the portable ones and forcing the probe
# to answer ABSENT left `test_sp4_kat` at 10/10 and dropped vshuf.b from 26 to
# 1 (the probe's own instruction).  A gate that only asks "is the mnemonic
# present at least once?" therefore cannot fail for that case.
#
# The lower bounds below are regression anchors: they are what the current
# kernels emit under the project's own compiler and flags.  A refactor that
# legitimately changes the count updates them; a refactor that drops the ISA
# path cannot.
#
# Usage:
#   scripts/check-sp4-isa-mnemonics.sh [--build-root DIR] [--list]
#
# Environment (all optional):
#   AEAD_SP4_OBJDUMP_<ARCH>   objdump program for that arch
#
# Exit status: 0 when every family is present in sufficient quantity, 1
# otherwise.
#
set -u

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
BUILD_ROOT="${ROOT_DIR}/build"

usage() {
    sed -n '2,28p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
    exit "${1:-0}"
}

while [ $# -gt 0 ]; do
    case "$1" in
        --build-root) shift; BUILD_ROOT="${1:-}" ;;
        --build-root=*) BUILD_ROOT="${1#*=}" ;;
        --list) usage 0 ;;
        -h|--help) usage 0 ;;
        *) echo "error: unknown argument '$1'" >&2; usage 2 ;;
    esac
    shift
done

# arch | object | objdump | mnemonic regex | minimum | human name
CHECKS=$(cat <<'EOF'
s390x|build/sp4-s390x/CMakeFiles/aead.dir/src/sp4/s390x.c.o|s390x-linux-gnu-objdump|verllf|4|VX verllf (ChaCha20 rotate)
s390x|build/sp4-s390x/CMakeFiles/aead.dir/src/sp4/s390x.c.o|s390x-linux-gnu-objdump|vaf|8|VX vaf (ChaCha20 32-bit add)
riscv64|build/sp4-riscv64/CMakeFiles/aead.dir/src/sp4/riscv64.c.o|riscv64-linux-gnu-objdump|aes64es|4|Zkne middle/final round instructions
riscv64|build/sp4-riscv64/CMakeFiles/aead.dir/src/sp4/riscv64.c.o|riscv64-linux-gnu-objdump|aes64im|2|aes64im (InvMixColumns)
riscv64|build/sp4-riscv64/CMakeFiles/aead.dir/src/sp4/riscv64.c.o|riscv64-linux-gnu-objdump|clmulh|2|Zbkc clmulh (GHASH carry-less mul, high)
riscv64|build/sp4-riscv64/CMakeFiles/aead.dir/src/sp4/riscv64_rvv.c.o|riscv64-linux-gnu-objdump|vadd\.vv|30|RVV vadd.vv (ChaCha20 quarter round)
mips64|build/sp4-mips64/CMakeFiles/aead.dir/src/sp4/mips64.c.o|mips64-linux-gnuabi64-objdump|vshf\.b|8|MSA vshf.b (byte shuffle)
mips64|build/sp4-mips64/CMakeFiles/aead.dir/src/sp4/mips64.c.o|mips64-linux-gnuabi64-objdump|addv\.w|30|MSA addv.w (ChaCha20 quarter round)
loongarch64|build/sp4-loongarch64/CMakeFiles/aead.dir/src/sp4/loongarch64.c.o|loongarch64-linux-gnu-objdump|vshuf\.b|20|LSX vshuf.b (byte shuffle)
loongarch64|build/sp4-loongarch64/CMakeFiles/aead.dir/src/sp4/loongarch64.c.o|loongarch64-linux-gnu-objdump|vadd\.w|40|LSX vadd.w (ChaCha20 quarter round)
ppc64le|build/sp4-ppc64le/CMakeFiles/aead.dir/src/sp4/ppc64le.c.o|powerpc64le-linux-gnu-objdump|vcipher|50|vcipher (AES forward round)
ppc64le|build/sp4-ppc64le/CMakeFiles/aead.dir/src/sp4/ppc64le.c.o|powerpc64le-linux-gnu-objdump|vncipher|8|vncipher (AES inverse round)
ppc64le|build/sp4-ppc64le/CMakeFiles/aead.dir/src/sp4/ppc64le.c.o|powerpc64le-linux-gnu-objdump|vpmsumd|4|vpmsumd (GHASH carry-less multiply)
EOF
)

# A kernel can exist, be compiled with the right ISA, and still be dead weight
# because the backend table publishes the portable one instead.  Nothing at
# runtime can see that: the vector, GCM and use-counter tests all pass either
# way (the SP4 counting shims credit the backend whichever function they wrap),
# so the only local evidence is the table's own reference.
#
# There are TWO tables per backend -- the counting-shim side (test builds) and
# the shipped side -- and they are edited separately.  Checking the object only
# covers whichever one was compiled last, so the source is checked as well:
# test and shipped must agree, or a release build silently loses the kernel
# while the test suite stays green.  Measured: reverting only the shipped
# branch left this gate passing when it looked at objects alone.
SLOT_SOURCE_CHECKS=$(cat <<'EOF'
ppc64le|src/sp4/sp4_ops.c|aead_ppc_ghash|GHASH slot publishes the vpmsumd kernel in both tables
riscv64|src/sp4/sp4_ops.c|aead_riscv64_ghash|GHASH slot publishes the clmul kernel in both tables
EOF
)

SLOT_CHECKS=$(cat <<'EOF'
ppc64le|build/sp4-ppc64le/CMakeFiles/aead.dir/src/sp4/sp4_ops.c.o|powerpc64le-linux-gnu-nm|aead_ppc_ghash|GHASH slot publishes the vpmsumd kernel
riscv64|build/sp4-riscv64/CMakeFiles/aead.dir/src/sp4/sp4_ops.c.o|riscv64-linux-gnu-nm|aead_riscv64_ghash|GHASH slot publishes the clmul kernel
EOF
)

FAILURES=0
SKIPPED=0
CHECKED=0

echo "== SP4 instruction-mnemonic gate (build root: ${BUILD_ROOT})"
echo

while IFS='|' read -r arch obj odesc regex min name; do
    [ -n "${arch}" ] || continue

    full="${ROOT_DIR}/${obj}"
    if [ ! -f "${full}" ]; then
        printf '  SKIP  %-12s %-42s object not built\n' "${arch}" "${name}"
        SKIPPED=$((SKIPPED + 1))
        continue
    fi

    env_od="AEAD_SP4_OBJDUMP_$(echo "${arch}" | tr '[:lower:]' '[:upper:]')"
    eval "od=\${${env_od}:-}"
    [ -n "${od}" ] || od="${odesc}"

    if ! command -v "${od}" >/dev/null 2>&1; then
        printf '  SKIP  %-12s %-42s %s not found\n' "${arch}" "${name}" "${od}"
        SKIPPED=$((SKIPPED + 1))
        continue
    fi

    n=$("${od}" -d "${full}" 2>/dev/null | grep -cE "${regex}" || true)
    CHECKED=$((CHECKED + 1))
    if [ "${n}" -ge "${min}" ]; then
        printf '  OK    %-12s %-42s %4s (min %s)\n' "${arch}" "${name}" "${n}" "${min}"
    else
        printf '  FAIL  %-12s %-42s %4s < min %s\n' "${arch}" "${name}" "${n}" "${min}"
        FAILURES=$((FAILURES + 1))
    fi
done <<< "${CHECKS}"

echo
echo "-- backend tables reference the native kernels --"

while IFS='|' read -r arch obj nmdesc sym name; do
    [ -n "${arch}" ] || continue

    full="${ROOT_DIR}/${obj}"
    if [ ! -f "${full}" ]; then
        printf '  SKIP  %-12s %-42s object not built\n' "${arch}" "${name}"
        SKIPPED=$((SKIPPED + 1))
        continue
    fi

    env_nm="AEAD_SP4_NM_$(echo "${arch}" | tr '[:lower:]' '[:upper:]')"
    eval "nm=\${${env_nm}:-}"
    [ -n "${nm}" ] || nm="${nmdesc}"

    if ! command -v "${nm}" >/dev/null 2>&1; then
        printf '  SKIP  %-12s %-42s %s not found\n' "${arch}" "${name}" "${nm}"
        SKIPPED=$((SKIPPED + 1))
        continue
    fi

    CHECKED=$((CHECKED + 1))
    if "${nm}" "${full}" 2>/dev/null \
        | grep -qE "^[0-9a-fA-F]*[[:space:]]+U[[:space:]]+${sym}\$"; then
        printf '  OK    %-12s %-42s referenced\n' "${arch}" "${name}"
    else
        printf '  FAIL  %-12s %-42s table does not reference %s\n' \
            "${arch}" "${name}" "${sym}"
        FAILURES=$((FAILURES + 1))
    fi
done <<< "${SLOT_CHECKS}"

echo
echo "-- both tables name the native kernel (shim + shipped) --"

while IFS='|' read -r arch src sym name; do
    [ -n "${arch}" ] || continue

    full="${ROOT_DIR}/${src}"
    if [ ! -f "${full}" ]; then
        printf '  SKIP  %-12s %-42s source not found\n' "${arch}" "${name}"
        SKIPPED=$((SKIPPED + 1))
        continue
    fi

    n=$(grep -c "\b${sym}\b" "${full}" 2>/dev/null || true)
    CHECKED=$((CHECKED + 1))
    if [ "${n}" -ge 2 ]; then
        printf '  OK    %-12s %-42s %s reference(s)\n' "${arch}" "${name}" "${n}"
    else
        printf '  FAIL  %-12s %-42s only %s reference(s), need 2\n' \
            "${arch}" "${name}" "${n}"
        FAILURES=$((FAILURES + 1))
    fi
done <<< "${SLOT_SOURCE_CHECKS}"

echo
# A run that checked nothing proves nothing, and exiting 0 for it makes an
# empty build look like a passing gate: build-all's run_stage records rc=0 as
# PASS and prints no reason.  The five backends are the whole subject of this
# gate, so the absence of every one of them is a broken invocation (wrong
# --build-root, or the SP4 trees were never configured), not a clean skip.
# Individual missing objects are still a legitimate SKIP below, because a
# partially-configured tree is normal while the same run can still verify the
# rest.
if [ "${CHECKED}" -eq 0 ]; then
    echo "RESULT: FAIL -- no SP4 backend object or source was checked under ${BUILD_ROOT}; the scan is not working" >&2
    exit 1
fi
if [ "${FAILURES}" -ne 0 ]; then
    echo "RESULT: FAIL (${FAILURES} of ${CHECKED} below the minimum, ${SKIPPED} skipped)"
    exit 1
fi
echo "RESULT: PASS (${CHECKED} checked, ${SKIPPED} skipped)"
exit 0
