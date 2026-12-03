#!/usr/bin/env bash
#
# Negative control for the s390x big-endian gate.
#
# A gate that cannot fail proves nothing. This script builds a throw-away copy
# of the tree, flips aead_load_be32() in src/core/aead_internal.h to
# little-endian semantics, and asserts that the s390x gate now FAILS. The real
# src/ tree is never modified: the mutation happens on a copy under a temporary
# directory, and the original file is hashed before and after to prove it.
#
# Sequence (three gate runs on the copy, all with --tree):
#   1. pristine  -> must PASS   (the copy is a faithful build of the real tree)
#   2. mutated   -> must FAIL   (the gate detects the byte-order defect)
#   3. restored  -> must PASS   (the failure in step 2 came from the mutation,
#                                not from the copy or a flaky test)
#
# Usage:
#   scripts/verify-s390x-gate.sh [--full] [--keep] [--verbose]
#
#   --full    run the whole suite instead of the quick (soft + aead) set.
#             Slower; the quick set already exercises every load_be32 user.
#   --keep    keep the temporary tree for inspection (path is printed).
#
# Exit status:
#   0  GATE WORKS: the mutation was caught and the pristine tree passes
#   1  GATE BROKEN: the mutation survived, or the pristine tree did not pass
#   3  toolchain missing (SKIPPED, not a failure of the gate)
#
set -uo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

FULL=0
KEEP=0
VERBOSE=0

CROSS_CC="${AEAD_S390X_CC:-s390x-linux-gnu-gcc}"
EMU="${AEAD_S390X_QEMU:-qemu-s390x}"
SYSROOT="${AEAD_S390X_SYSROOT:-/usr/s390x-linux-gnu}"

usage() {
    sed -n '2,30p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
    exit "${1:-0}"
}

while [ $# -gt 0 ]; do
    case "$1" in
        --full)      FULL=1 ;;
        --keep)      KEEP=1 ;;
        --verbose|-v) VERBOSE=1 ;;
        -h|--help)   usage 0 ;;
        *) echo "error: unknown argument '$1'" >&2; usage 2 ;;
    esac
    shift
done

for tool in "${CROSS_CC}" "${EMU}"; do
    if ! command -v "${tool}" >/dev/null 2>&1; then
        echo "SKIPPED: s390x gate negative control (missing ${tool})"
        echo "SKIPPED"
        exit 3
    fi
done
if [ ! -d "${SYSROOT}" ]; then
    echo "SKIPPED: s390x gate negative control (missing sysroot ${SYSROOT})"
    echo "SKIPPED"
    exit 3
fi

SRC_HDR="${ROOT_DIR}/src/core/aead_internal.h"
[ -f "${SRC_HDR}" ] || { echo "error: missing ${SRC_HDR}" >&2; exit 3; }

hash_of() {
    if command -v sha256sum >/dev/null 2>&1; then
        sha256sum "$1" | cut -d' ' -f1
    else
        cksum "$1" | tr -d '\n'
    fi
}

ORIG_HASH="$(hash_of "${SRC_HDR}")"

WORK="$(mktemp -d "${TMPDIR:-/tmp}/aead-s390x-gate.XXXXXX")"
cleanup() {
    if [ "${KEEP}" -eq 1 ]; then
        echo "   kept temporary tree: ${WORK}"
    else
        rm -rf "${WORK}"
    fi
}
trap cleanup EXIT

COPY="${WORK}/tree"
mkdir -p "${COPY}"

# Copy only what the gate needs. tests/vectors is ~300 MB of generated data of
# which the gate only includes the KAT headers.
echo "== preparing throw-away tree: ${COPY}"
mkdir -p "${COPY}/src" "${COPY}/include" "${COPY}/tests" "${COPY}/scripts"
for d in core soft modes aead; do
    [ -d "${ROOT_DIR}/src/${d}" ] && cp -a "${ROOT_DIR}/src/${d}" "${COPY}/src/"
done
cp -a "${ROOT_DIR}/include/." "${COPY}/include/"
for d in harness soft modes aead api smoke selftest digest; do
    [ -d "${ROOT_DIR}/tests/${d}" ] && cp -a "${ROOT_DIR}/tests/${d}" "${COPY}/tests/"
done
if [ -d "${ROOT_DIR}/tests/vectors" ]; then
    mkdir -p "${COPY}/tests/vectors"
    find "${ROOT_DIR}/tests/vectors" -maxdepth 2 -type f -name '*.h' \
        -exec cp -a {} "${COPY}/tests/vectors/" \; 2>/dev/null
fi
cp -a "${SCRIPT_DIR}/build-s390x-endian.sh" "${COPY}/scripts/"
[ -f "${ROOT_DIR}/tests/qemu-s390x.expect" ] && \
    cp -a "${ROOT_DIR}/tests/qemu-s390x.expect" "${COPY}/tests/"

GATE="${COPY}/scripts/build-s390x-endian.sh"
[ -f "${GATE}" ] || { echo "error: gate script missing in copy" >&2; exit 3; }

GATE_ARGS=(--tree "${COPY}")
[ "${FULL}" -eq 1 ] || GATE_ARGS+=(--quick)

run_gate() {
    local label="$1" log="$2"
    echo "== gate run: ${label}"
    if bash "${GATE}" "${GATE_ARGS[@]}" >"${log}" 2>&1; then
        echo "   ${label}: PASS"
        return 0
    fi
    echo "   ${label}: FAIL"
    if [ "${VERBOSE}" -eq 1 ]; then
        sed 's/^/   | /' "${log}" | tail -40
    else
        grep -E 'FAIL|RESULT:' "${log}" | head -12 | sed 's/^/   | /'
    fi
    return 1
}

# ---------------------------------------------------------------------------
# 1. Pristine copy must pass
# ---------------------------------------------------------------------------
if ! run_gate "pristine copy" "${WORK}/gate-pristine.log"; then
    echo "GATE BROKEN: pristine copy does not pass on s390x"
    exit 1
fi

# ---------------------------------------------------------------------------
# 2. Mutate aead_load_be32 to little-endian semantics on the copy only
# ---------------------------------------------------------------------------
HDR="${COPY}/src/core/aead_internal.h"
echo "== mutating aead_load_be32 (little-endian semantics) in the copy"

awk '
    /^AEAD_INLINE uint32_t aead_load_be32\(const uint8_t \*p\) \{/ {
        print "AEAD_INLINE uint32_t aead_load_be32(const uint8_t *p) {";
        print "    /* GATE MUTATION: little-endian semantics (must be caught) */";
        print "    return (uint32_t)p[0] | ((uint32_t)p[1] << 8)";
        print "         | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);";
        print "}";
        skip = 1;
        next;
    }
    skip == 1 {
        if ($0 ~ /^\}/) { skip = 0 }
        next;
    }
    { print }
' "${HDR}" > "${HDR}.mut" && mv "${HDR}.mut" "${HDR}"

# The mutation must be present and must be the little-endian form.
if ! grep -q 'GATE MUTATION' "${HDR}"; then
    echo "GATE BROKEN: mutation did not apply (pattern changed?)"
    exit 1
fi
if ! sed -n '/GATE MUTATION/,/^}/p' "${HDR}" | grep -q 'p\[0\] | ((uint32_t)p\[1\] << 8)'; then
    echo "GATE BROKEN: mutation is not little-endian (pattern changed?)"
    exit 1
fi
if [ "$(hash_of "${HDR}")" = "$(hash_of "${SRC_HDR}")" ]; then
    echo "GATE BROKEN: copy header is identical to the original after mutation"
    exit 1
fi
echo "   mutation applied (real ${SRC_HDR##*/} untouched)"

# ---------------------------------------------------------------------------
# 3. Mutated copy must fail
# ---------------------------------------------------------------------------
if run_gate "mutated copy" "${WORK}/gate-mutated.log"; then
    echo "GATE BROKEN: mutation survived (tests still pass on big-endian)"
    exit 1
fi
CAUGHT="$(grep -cE 'FAIL|RESULT: FAIL' "${WORK}/gate-mutated.log" || true)"
echo "   mutation caught by ${CAUGHT} failure line(s)"

# ---------------------------------------------------------------------------
# 4. Restore from the original and prove the tree passes again
# ---------------------------------------------------------------------------
cp -a "${SRC_HDR}" "${HDR}"
if [ "$(hash_of "${HDR}")" != "${ORIG_HASH}" ]; then
    echo "GATE BROKEN: restored copy does not match the original header"
    exit 1
fi
if ! run_gate "restored copy" "${WORK}/gate-restored.log"; then
    echo "GATE BROKEN: restored copy does not pass (failure was not the mutation)"
    exit 1
fi

# ---------------------------------------------------------------------------
# 5. The real source tree must be byte-identical to what we started with
# ---------------------------------------------------------------------------
if [ "$(hash_of "${SRC_HDR}")" != "${ORIG_HASH}" ]; then
    echo "GATE BROKEN: the real ${SRC_HDR} was modified by this script"
    exit 1
fi

echo ""
echo "  pristine : PASS"
echo "  mutated  : FAIL (as required)"
echo "  restored : PASS"
echo "  real src : unchanged"
echo "GATE WORKS: mutation caught"
exit 0
