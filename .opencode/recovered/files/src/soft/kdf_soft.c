







































































































































































































































































































































































































































 *
 * The generator streams one block at a time so no label||seed buffer and no
 * output-sized allocation is needed.
 */
typedef struct kdf_pgen {
    aead_digest_alg alg;
    const uint8_t *secret;
    size_t secret_len;
    const uint8_t *label;
    size_t label_len;
    const uint8_t *seed;
    size_t seed_len;
    /* Optional second seed part, concatenated after `seed`.  Used by the
     * RFC 5705 exporter so client_random || server_random || context needs no
     * temporary buffer of unbounded size. */
    const uint8_t *seed2;
    size_t seed2_len;
    const uint8_t *seed3;
    size_t seed3_len;
    uint8_t a[KDF_MAX_DIGEST];
    size_t a_len;
    int started;
} kdf_pgen;

static aead_status kdf_pgen_start_ex(kdf_pgen *g, aead_digest_alg alg,
                                     const uint8_t *secret, size_t secret_len,
                                     const uint8_t *label, size_t label_len,
                                     const uint8_t *seed, size_t seed_len,
                                     const uint8_t *seed2, size_t seed2_len,
                                     const uint8_t *seed3, size_t seed3_len)
{
    aead_hmac_ctx ctx;
    aead_status st;

    g->alg = alg;
    g->secret = secret;
    g->secret_len = secret_len;
    g->label = label;
    g->label_len = label_len;
    g->seed = seed;
    g->seed_len = seed_len;
    g->seed2 = seed2;
    g->seed2_len = seed2_len;
    g->seed3 = seed3;
    g->seed3_len = seed3_len;
    g->a_len = 0u;
    g->started = 0;

    /* A(1) = HMAC(secret, label || seed || seed2 || seed3). */
    st = aead_hmac_init(&ctx, alg, secret, secret_len);
    if (st == AEAD_OK) {
        st = aead_hmac_update(&ctx, label, label_len);
    }
    if (st == AEAD_OK) {
        st = aead_hmac_update(&ctx, seed, seed_len);
    }
    if (st == AEAD_OK && seed2_len != 0u) {
        st = aead_hmac_update(&ctx, seed2, seed2_len);
    }
    if (st == AEAD_OK && seed3_len != 0u) {



















































































































        return st;
    }
    return kdf_tls12_prf_label(alg, secret, secret_len,
                               (const uint8_t *)(const void *)label,
                               strlen(label), seed, seed_len, out, out_len);
}

/* ------------------------------------------------------------------ */
/* TLS 1.0/1.1 PRF (RFC 2246 section 5)                                */
/* ------------------------------------------------------------------ */

/*
 * out = P_MD5(S1, label || seed) XOR P_SHA1(S2, label || seed).
 *
 * MD5 emits 16 bytes per block and SHA-1 20, so the two streams are consumed
 * in 80-byte chunks (LCM(16, 20)); that keeps the XOR position-wise without
 * buffering either stream.
 */
#define KDF_TLS10_CHUNK 80u

aead_status aead_tls10_prf(const uint8_t *secret, size_t secret_len,
                           const char *label, const uint8_t *seed,
                           size_t seed_len, uint8_t *out, size_t out_len)
{
    kdf_pgen md5;
    kdf_pgen sha1;
    uint8_t m[KDF_TLS10_CHUNK];
    uint8_t s[KDF_TLS10_CHUNK];
    uint8_t chunk[KDF_TLS10_CHUNK];
    size_t half;
    size_t label_len;
    size_t off = 0u;
    aead_status st;

    if (secret == NULL && secret_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (label == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (seed == NULL && seed_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (out == NULL && out_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (strlen(label) > 255u) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (out_len == 0u) {
        return AEAD_OK;
    }

    half = (secret_len + 1u) / 2u;
    label_len = strlen(label);

    st = kdf_pgen_start(&md5, AEAD_DIGEST_MD5, secret, half, label, label_len,
                        seed, seed_len);
    if (st == AEAD_OK) {
        st = kdf_pgen_start(&sha1, AEAD_DIGEST_SHA1, secret + (secret_len - half),
                            half, label, label_len, seed, seed_len);
    }

    while (st == AEAD_OK && off < out_len) {
        size_t i;
        size_t n;

        for (i = 0u; i < 5u && st == AEAD_OK; i++) {
            size_t got = 0u;



































































































































































































































































































































































































































































































































































































aead_status aead_tls12_exporter(aead_digest_alg alg,
                                const uint8_t master_secret[48],
                                const uint8_t *label, size_t label_len,
                                const uint8_t client_random[32],
                                const uint8_t server_random[32],
                                const uint8_t *context, size_t context_len,
                                int use_context, uint8_t *out, size_t out_len)
{
    kdf_pgen g;
    uint8_t seed[2u * AEAD_TLS12_RANDOM_BYTES];
    uint8_t clen[2];
    uint8_t blk[KDF_MAX_DIGEST];
    size_t blk_len = 0u;
    size_t off = 0u;
    aead_status st;

    if (master_secret == NULL || client_random == NULL
        || server_random == NULL || label == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (context == NULL && context_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (out == NULL && out_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (label_len > 255u) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (use_context && context_len > 0xFFFFu) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (out_len == 0u) {
        return AEAD_OK;
    }
    memcpy(seed, client_random, AEAD_TLS12_RANDOM_BYTES);
    memcpy(seed + AEAD_TLS12_RANDOM_BYTES, server_random,
           AEAD_TLS12_RANDOM_BYTES);

    if (use_context) {
        clen[0] = (uint8_t)(context_len >> 8);
        clen[1] = (uint8_t)(context_len & 0xFFu);
        st = kdf_pgen_start_ex(&g, alg, master_secret,
                               AEAD_TLS12_MASTER_SECRET_BYTES,
                               (const uint8_t *)(const void *)label, label_len,
                               seed, sizeof(seed), clen, sizeof(clen),
                               context, context_len);
    } else {
        st = kdf_pgen_start_ex(&g, alg, master_secret,
                               AEAD_TLS12_MASTER_SECRET_BYTES,
                               (const uint8_t *)(const void *)label, label_len,
                               seed, sizeof(seed), NULL, 0u, NULL, 0u);
    }
    while (st == AEAD_OK && off < out_len) {
        size_t n;

        st = kdf_pgen_next(&g, blk, &blk_len);
        if (st != AEAD_OK) {
            break;
        }
        n = out_len - off;
        if (n > blk_len) {
            n = blk_len;
        }
        memcpy(out + off, blk, n);
        off += n;
    }
    aead_secure_zero(&g, sizeof(g));
    aead_secure_zero(blk, sizeof(blk));
    aead_secure_zero(seed, sizeof(seed));
    return st;
}

/* ================================================================== */
/* TLS 1.0 / 1.1 key schedule (RFC 2246 s.6.3, s.8.1; RFC 4346 s.6.3) */
/* ================================================================== */

/*
 * TLS 1.0/1.1 use the MD5+SHA-1 combination PRF (RFC 2246 s.5) no matter
 * which cipher suite is negotiated, so the `alg` argument of the TLS 1.2
 * helpers has no equivalent here: the PRF is fixed by the version.
 */

aead_status aead_tls10_master_secret(const uint8_t *premaster_secret,
                                     size_t premaster_secret_len,
                                     const uint8_t client_random[32],
                                     const uint8_t server_random[32],
                                     uint8_t out[48])
{
    uint8_t seed[2u * AEAD_TLS12_RANDOM_BYTES];

    if (out == NULL || client_random == NULL || server_random == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (premaster_secret == NULL && premaster_secret_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    memcpy(seed, client_random, AEAD_TLS12_RANDOM_BYTES);
    memcpy(seed + AEAD_TLS12_RANDOM_BYTES, server_random,
           AEAD_TLS12_RANDOM_BYTES);
    return aead_tls10_prf(premaster_secret, premaster_secret_len,
                          "master secret", seed, sizeof(seed), out,
                          AEAD_TLS12_MASTER_SECRET_BYTES);
}

aead_status aead_tls10_key_block(const uint8_t master_secret[48],
                                 const uint8_t client_random[32],
                                 const uint8_t server_random[32],
                                 uint8_t *out, size_t out_len)
{
    uint8_t seed[2u * AEAD_TLS12_RANDOM_BYTES];

    if (master_secret == NULL || client_random == NULL
        || server_random == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (out == NULL && out_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    /* RFC 5246 s.6.3 / RFC 2246 s.6.3: server_random FIRST, then
     * client_random. */
    memcpy(seed, server_random, AEAD_TLS12_RANDOM_BYTES);
    memcpy(seed + AEAD_TLS12_RANDOM_BYTES, client_random,
           AEAD_TLS12_RANDOM_BYTES);
    return aead_tls10_prf(master_secret, AEAD_TLS12_MASTER_SECRET_BYTES,
                          "key expansion", seed, sizeof(seed), out, out_len);
}

aead_status aead_tls10_finished(const uint8_t master_secret[48], int is_client,
                                const uint8_t *handshake_hash,
                                size_t handshake_hash_len, uint8_t out[12])
{
    const char *label = (is_client != 0) ? "client finished"
                                         : "server finished";

    if (master_secret == NULL) {
