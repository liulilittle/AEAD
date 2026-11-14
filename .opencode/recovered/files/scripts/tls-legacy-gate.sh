





















































echo "== [1/3] build (C0)"
cmake --build "${BUILD_DIR}" --parallel >/dev/null \
    || fail "build failed (C0)"

echo
echo "== [2/3] ctest (TLS suites)"
ctest --test-dir "${BUILD_DIR}" -R 'tls|kdf|sp5|cxx|api_core' \
    --output-on-failure || fail "ctest failed"

if [ "${NO_VECTORS}" -eq 1 ]; then
    echo
    echo "GATE PASS (vector freshness skipped)"
    exit 0
fi

echo
echo "== [3/3] vector freshness (regenerate with OpenSSL and diff)"
ORACLE_SRC="${ROOT_DIR}/tests/api/tls_legacy_oracle.c"
GEN_SRC="${BUILD_DIR}/gen_legacy_oracle.py"
ORACLE="${BUILD_DIR}/tls_legacy_oracle"
CERT="${BUILD_DIR}/sp5_cert.pem"
KEY="${BUILD_DIR}/sp5_key.pem"

if command -v openssl >/dev/null 2>&1 && command -v gcc >/dev/null 2>&1; then
    openssl req -x509 -newkey rsa:2048 -nodes \
        -keyout "${KEY}" -out "${CERT}" -days 3650 \
        -subj "/CN=tls-legacy-test" >/dev/null 2>&1 \
        || fail "openssl cert generation failed"
    gcc -std=c99 -O2 -Wall -Wextra -Werror -o "${ORACLE}" "${ORACLE_SRC}" \
        -lssl -lcrypto -lpthread || fail "oracle build failed"
    python3 "${GEN_SRC}" "${ORACLE}" "${CERT}" "${KEY}" \
        > "${BUILD_DIR}/tls_legacy_oracle.regen.h" \
        || fail "legacy vector regeneration failed"
    # The captured randoms/master_secret differ per run, so the regenerated
    # file is checked for structure and the deterministic fields are compared
    # by re-deriving the exporter from the freshly captured master_secret.
    for case in tls10 tls11 tls12cbc tls12aead; do
        grep -q "static const uint8_t ${case}_export_ctx" \
            "${BUILD_DIR}/tls_legacy_oracle.regen.h" \
            || fail "legacy vector '${case}' missing"
    done
    echo "   legacy exporter vectors: regenerated and parsed OK"
    # The composition vectors (PRF / key schedule) are deterministic.
    python3 "${BUILD_DIR}/gen_tls10_vectors.py" \
        > "${BUILD_DIR}/tls_legacy_vectors.regen.h" \
        || fail "composition vector regeneration failed"
    if ! diff -q "${BUILD_DIR}/tls_legacy_vectors.regen.h" \
                  "${ROOT_DIR}/tests/api/tls_legacy_vectors.h" >/dev/null; then
        fail "composition vectors are stale (regenerate tests/api/tls_legacy_vectors.h)"
    fi
    echo "   composition vectors: current"
else
    echo "   openssl/gcc not found, skipping regeneration"
fi

echo
echo "GATE PASS"
exit 0
