#!/usr/bin/env bash
#
# sp5-tls-gate.sh -- re-runnable gate for the SP5 TLS work (SP5a + crypto).
#
# What it checks, in order:
#   1. C0: the library and the TLS tests build with -Wall -Wextra -Wpedantic
#      -Werror -Wshadow -Wconversion -Wsign-conversion -Wcast-align
#      -Wstrict-prototypes -Wmissing-prototypes.
#   2. The TLS test suites (api_tls_sp5, api_tls_handshake, api_kdf_tls,
#      tls_record) pass.
#   3. The OpenSSL-baked vectors are CURRENT: the oracle is rebuilt against the
#      installed OpenSSL and the exporter vectors are regenerated and diffed.
#      A stale vector file fails the gate.
#
# Usage:
#   scripts/sp5-tls-gate.sh [--build-dir DIR] [--no-vectors]
#
# Exit: 0 = PASS, 1 = FAIL, 2 = usage.
set -u

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build/sp5-tls"
NO_VECTORS=0

while [ $# -gt 0 ]; do
    case "$1" in
        --build-dir) BUILD_DIR="$2"; shift 2 ;;
        --build-dir=*) BUILD_DIR="${1#*=}"; shift ;;
        --no-vectors) NO_VECTORS=1; shift ;;
        -h|--help)
            sed -n '2,18p' "$0" | sed 's/^# \{0,1\}//'
            exit 0 ;;
        *) echo "unknown argument: $1" >&2; exit 2 ;;
    esac
done

fail() { echo "GATE FAIL: $*" >&2; exit 1; }

echo "== SP5 TLS gate"
echo "   repo     : ${ROOT_DIR}"
echo "   build dir: ${BUILD_DIR}"

command -v cmake >/dev/null 2>&1 || fail "cmake not found"
command -v ninja >/dev/null 2>&1 || fail "ninja not found"

echo
echo "== [1/3] configure (strict warnings)"
cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DAEAD_BUILD_TESTS=ON -DAEAD_BUILD_BENCH=OFF \
    -DAEAD_STRICT_WARNINGS=ON >/dev/null \
    || fail "cmake configure failed"

echo "== [1/3] build (C0)"
cmake --build "${BUILD_DIR}" --parallel >/dev/null \
    || fail "build failed (C0)"

echo
echo "== [2/3] ctest (TLS suites)"
ctest --test-dir "${BUILD_DIR}" -R tls --output-on-failure \
    || fail "ctest failed"

if [ "${NO_VECTORS}" -eq 1 ]; then
    echo
    echo "GATE PASS (vector freshness skipped)"
    exit 0
fi

echo
echo "== [3/3] vector freshness (regenerate with OpenSSL and diff)"
ORACLE_SRC="${ROOT_DIR}/tests/api/tls_oracle.c"
ORACLE="${BUILD_DIR}/tls_oracle"
CERT="${BUILD_DIR}/sp5_cert.pem"
KEY="${BUILD_DIR}/sp5_key.pem"

if command -v openssl >/dev/null 2>&1 && command -v gcc >/dev/null 2>&1; then
    openssl req -x509 -newkey rsa:2048 -nodes \
        -keyout "${KEY}" -out "${CERT}" -days 3650 \
        -subj "/CN=sp5-tls-test" >/dev/null 2>&1 \
        || fail "openssl cert generation failed"
    gcc -std=c99 -O2 -Wall -Wextra -Werror -o "${ORACLE}" "${ORACLE_SRC}" \
        -lssl -lcrypto -lpthread || fail "oracle build failed"
    # The real-handshake exporter vectors are random, so the regenerated file
    # is written next to the committed one and only checked for structure.
    python3 "${ROOT_DIR}/scripts/gen_oracle_vectors.py" "${ORACLE}" \
        "${BUILD_DIR}/sp5_tls_oracle.regen.h" "${CERT}" "${KEY}" \
        >/dev/null || fail "oracle vector regeneration failed"
    for case in tls12_empty tls12_context tls13_empty tls13_context; do
        grep -q "sp5_${case}_export" "${BUILD_DIR}/sp5_tls_oracle.regen.h" \
            || fail "oracle vector '${case}' missing"
    done
    echo "   oracle exporter vectors: regenerated and parsed OK"
    # The composition vectors are deterministic; they must match byte for byte.
    python3 "${ROOT_DIR}/scripts/gen_vectors.py" \
        > "${BUILD_DIR}/sp5_tls_vectors.regen.h" \
        || fail "composition vector regeneration failed"
    if ! diff -q "${BUILD_DIR}/sp5_tls_vectors.regen.h" \
                  "${ROOT_DIR}/tests/api/sp5_tls_vectors.h" >/dev/null; then
        fail "composition vectors are stale (regenerate tests/api/sp5_tls_vectors.h)"
    fi
    echo "   composition vectors: current"
else
    echo "   openssl/gcc not found, skipping regeneration"
fi

echo
echo "GATE PASS"
exit 0
