


































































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
    python3 "${BUILD_DIR}/gen_oracle_vectors.py" "${ORACLE}" \
        "${BUILD_DIR}/sp5_tls_oracle.regen.h" "${CERT}" "${KEY}" \
        >/dev/null || fail "oracle vector regeneration failed"
    for case in tls12_empty tls12_context tls13_empty tls13_context; do
        grep -q "sp5_${case}_export" "${BUILD_DIR}/sp5_tls_oracle.regen.h" \
            || fail "oracle vector '${case}' missing"
    done
    echo "   oracle exporter vectors: regenerated and parsed OK"
    # The composition vectors are deterministic; they must match byte for byte.
    python3 "${BUILD_DIR}/gen_vectors.py" \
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
