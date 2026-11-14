


























































































































































































































    AEAD_TLS_STATUS_DISCOURAGED,     /* SHOULD NOT (cited)                 */
    AEAD_TLS_STATUS_NOT_A_CIPHER,    /* SCSV / signalling value            */
    AEAD_TLS_STATUS_UNASSIGNED
} aead_tls_status;

/*
 * Report the current normative status of a suite, with the reason string
 * citing the RFC that makes the statement.  `reason` may be NULL.
 *
 * The rules applied, each traceable to a document rather than to taste:
 *   RFC 7465  any RC4 suite                 -> DEPRECATED (MUST NOT)
 *   RFC 8996  TLS 1.0/1.1-only suites       -> DEPRECATED
 *   RFC 10015 TLS 1.2 static RSA kex        -> DEPRECATED (MUST NOT offer)
 *   RFC 10015 TLS 1.2 non-ephemeral FFDH    -> DEPRECATED (MUST NOT offer)
 *   RFC 10015 TLS 1.2 static ECDH suites    -> DISCOURAGED
 *   RFC 10015 TLS 1.2 ephemeral FFDH        -> DISCOURAGED
 *   RFC 9150  TLS_SHA256_SHA256/_SHA384     -> DEPRECATED (integrity only)
 *   NULL-encryption suites                  -> DEPRECATED
 *   3DES / DES / RC2 / IDEA / export-grade  -> DEPRECATED
 *   SCSV signalling values                  -> NOT_A_CIPHER
 * Everything else keeps status OK; this function is deliberately silent about
 * suites it cannot classify from the registry alone.
 */
AEAD_API aead_tls_status aead_tls_suite_status(const aead_tls_suite_info *s,
                                               const char **reason);

/*
 * 1 when the suite satisfies the TLS 1.2 profile that F:\tctp mandates:
 *   ECDHE key exchange, AEAD cipher (GCM / ChaCha20-Poly1305), ephemeral,
 *   no CBC, no RC4, no 3DES, no static RSA, no finite-field DH.
