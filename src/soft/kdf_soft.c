/*
 * kdf_soft.c -- generic HMAC (RFC 2104), HKDF (RFC 5869), TLS 1.2 PRF
 * (RFC 5246 section 5), TLS 1.0/1.1 PRF (RFC 2246 section 5) and the
 * TLS 1.3 key schedule (RFC 8446 section 7.1).
 *
 * Everything here is built on the generic digest layer (aead_digest.h): no
 * compression function is duplicated, so the SHA-NI / AVX2 / AVX-512 kernels
 * are used automatically when the CPU offers them.
 *
 * Only fixed-output digests can be used: an XOF has no HMAC construction, and
 * aead_digest_out_bytes() returns 0 for SHAKE, which is the gate below.
 *
 * Copyright waived (CC0-1.0).
 */
#include <aead/aead_kdf.h>

#include <aead/aead_common.h>
#include <aead/aead_digest.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Private layout                                                      */
/* ------------------------------------------------------------------ */

/*
 * HMAC context, 1088 bytes:
 *   0    64   header (magic, alg, state, reserved)
 *   64  512   inner digest context
 *   576 512   outer digest context
 *
 * The two digest contexts are 64-byte aligned because the outer array starts
 * 64-byte aligned and 64 + 512 is a multiple of 64.  The aead_digest_ctx type
 * itself requires 64-byte alignment, so the pointers are derived through void*
 * to keep -Wcast-align quiet without relaxing the requirement.
 */
#define KDF_HMAC_MAGIC   0x4b444648u /* "HDFK" little endian */
#define KDF_SCHED_MAGIC  0x4b445331u /* "1SDK" little endian */
#define KDF_HMAC_OFF_IN  64u
#define KDF_HMAC_OFF_OUT 576u

#define KDF_STATE_READY  1u
#define KDF_STATE_FINAL  2u

#define KDF_MAX_BLOCK    128u   /* SHA-384/512 block size */
#define KDF_MAX_DIGEST   64u

typedef struct kdf_hmac_hdr {
    uint32_t magic;
    uint8_t  alg;
    uint8_t  state;
    uint16_t reserved;
    uint32_t flags;
    uint32_t reserved2;
    uint8_t  pad[48];
} kdf_hmac_hdr;

AEAD_STATIC_ASSERT(sizeof(kdf_hmac_hdr) == KDF_HMAC_OFF_IN, kdf_hmac_hdr_is_64);
AEAD_STATIC_ASSERT(KDF_HMAC_OFF_IN + 2u * AEAD_DIGEST_CTX_BYTES
                   <= AEAD_HMAC_CTX_BYTES, kdf_hmac_fits);

/*
 * TLS 1.3 schedule context, 128 bytes:
 *   0   16   header (magic, alg, stage, reached, reserved)
 *   16  64   the secret of the newest stage
 *   80  48   pad
 *
 * Only the newest secret is retained; a caller that needs an older one keeps
 * its own copy (the one-shot helpers exist for exactly that).
 */
#define KDF_SCHED_OFF_SECRET 16u
#define KDF_SCHED_SECRET_MAX 64u

typedef struct kdf_sched_hdr {
    uint32_t magic;
    uint8_t  alg;
    uint8_t  stage;    /* aead_tls13_stage of the stored secret */
    uint8_t  reached;  /* bit n set when stage n has been computed */
    uint8_t  reserved;
    uint32_t flags;
    uint32_t reserved2;
} kdf_sched_hdr;

AEAD_STATIC_ASSERT(sizeof(kdf_sched_hdr) == KDF_SCHED_OFF_SECRET,
                   kdf_sched_hdr_is_16);
AEAD_STATIC_ASSERT(KDF_SCHED_OFF_SECRET + KDF_SCHED_SECRET_MAX
                   <= AEAD_TLS13_SCHEDULE_BYTES, kdf_sched_fits);

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

static kdf_hmac_hdr *kdf_hmac_hdr_of(aead_hmac_ctx *ctx)
{
    return (kdf_hmac_hdr *)(void *)ctx->opaque;
}

static aead_digest_ctx *kdf_hmac_inner(aead_hmac_ctx *ctx)
{
    return (aead_digest_ctx *)(void *)(ctx->opaque + KDF_HMAC_OFF_IN);
}

static aead_digest_ctx *kdf_hmac_outer(aead_hmac_ctx *ctx)
{
    return (aead_digest_ctx *)(void *)(ctx->opaque + KDF_HMAC_OFF_OUT);
}

static kdf_sched_hdr *kdf_sched_hdr_of(aead_tls13_key_schedule *sched)
{
    return (kdf_sched_hdr *)(void *)sched->opaque;
}

static uint8_t *kdf_sched_secret(aead_tls13_key_schedule *sched)
{
    return sched->opaque + KDF_SCHED_OFF_SECRET;
}

/* A fixed-output digest with an HMAC construction, or 0. */
static int kdf_alg_usable(aead_digest_alg alg)
{
    if ((int)alg <= (int)AEAD_DIGEST_NONE || (int)alg >= (int)AEAD_DIGEST_COUNT) {
        return 0;
    }
    return aead_digest_out_bytes(alg) != 0u;
}

/* ------------------------------------------------------------------ */
/* Generic HMAC                                                        */
/* ------------------------------------------------------------------ */

size_t aead_hmac_ctx_bytes(aead_digest_alg alg)
{
    if (!kdf_alg_usable(alg)) {
        return 0u;
    }
    return AEAD_HMAC_CTX_BYTES;
}

aead_status aead_hmac_init(aead_hmac_ctx *ctx, aead_digest_alg alg,
                           const uint8_t *key, size_t key_len)
{
    uint8_t pad[KDF_MAX_BLOCK];
    uint8_t khash[KDF_MAX_DIGEST];
    const uint8_t *k = key;
    size_t klen = key_len;
    size_t block;
    size_t i;
    aead_status st;

    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (key == NULL && key_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!kdf_alg_usable(alg)) {
        return AEAD_ERR_INVALID_ARG;
    }

    memset(ctx, 0, sizeof(*ctx));
    kdf_hmac_hdr_of(ctx)->magic = KDF_HMAC_MAGIC;
    kdf_hmac_hdr_of(ctx)->alg = (uint8_t)alg;
    kdf_hmac_hdr_of(ctx)->state = (uint8_t)KDF_STATE_READY;

    block = aead_digest_block_bytes(alg);
    if (block == 0u || block > KDF_MAX_BLOCK) {
        aead_secure_zero(ctx, sizeof(*ctx));
        return AEAD_ERR_INVALID_ARG;
    }

    /* RFC 2104: a key longer than the block is hashed first. */
    if (klen > block) {
        size_t kh_len = 0u;

        st = aead_digest(alg, k, klen, khash, sizeof(khash), &kh_len);
        if (st != AEAD_OK) {
            aead_secure_zero(ctx, sizeof(*ctx));
            return st;
        }
        k = khash;
        klen = kh_len;
    }

    st = aead_digest_init(kdf_hmac_inner(ctx), alg);
    if (st == AEAD_OK) {
        st = aead_digest_init(kdf_hmac_outer(ctx), alg);
    }

    for (i = 0u; i < block && st == AEAD_OK; i++) {
        uint8_t b = (i < klen) ? k[i] : 0u;

        pad[i] = (uint8_t)(b ^ 0x36u);
    }
    if (st == AEAD_OK) {
        st = aead_digest_update(kdf_hmac_inner(ctx), pad, block);
    }
    for (i = 0u; i < block && st == AEAD_OK; i++) {
        uint8_t b = (i < klen) ? k[i] : 0u;

        pad[i] = (uint8_t)(b ^ 0x5cu);
    }
    if (st == AEAD_OK) {
        st = aead_digest_update(kdf_hmac_outer(ctx), pad, block);
    }

    aead_secure_zero(pad, sizeof(pad));
    aead_secure_zero(khash, sizeof(khash));
    if (st != AEAD_OK) {
        aead_secure_zero(ctx, sizeof(*ctx));
    }
    return st;
}

aead_status aead_hmac_update(aead_hmac_ctx *ctx, const uint8_t *data,
                             size_t len)
{
    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (kdf_hmac_hdr_of(ctx)->magic != KDF_HMAC_MAGIC) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (kdf_hmac_hdr_of(ctx)->state != (uint8_t)KDF_STATE_READY) {
        return AEAD_ERR_STATE;
    }
    return aead_digest_update(kdf_hmac_inner(ctx), data, len);
}

aead_status aead_hmac_final(aead_hmac_ctx *ctx, uint8_t *mac, size_t mac_cap,
                            size_t *mac_len)
{
    uint8_t inner[KDF_MAX_DIGEST];
    size_t inner_len = 0u;
    size_t need;
    aead_status st;

    if (ctx == NULL || mac == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (kdf_hmac_hdr_of(ctx)->magic != KDF_HMAC_MAGIC) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (kdf_hmac_hdr_of(ctx)->state != (uint8_t)KDF_STATE_READY) {
        return AEAD_ERR_STATE;
    }

    need = aead_digest_out_bytes((aead_digest_alg)kdf_hmac_hdr_of(ctx)->alg);
    if (need == 0u) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (mac_cap < need) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }

    st = aead_digest_final(kdf_hmac_inner(ctx), inner, sizeof(inner),
                           &inner_len);
    if (st == AEAD_OK) {
        st = aead_digest_update(kdf_hmac_outer(ctx), inner, inner_len);
    }
    if (st == AEAD_OK) {
        st = aead_digest_final(kdf_hmac_outer(ctx), mac, mac_cap, mac_len);
    }
    aead_secure_zero(inner, sizeof(inner));
    if (st == AEAD_OK) {
        kdf_hmac_hdr_of(ctx)->state = (uint8_t)KDF_STATE_FINAL;
    }
    return st;
}

void aead_hmac_clear(aead_hmac_ctx *ctx)
{
    if (ctx == NULL) {
        return;
    }
    aead_secure_zero(ctx, sizeof(*ctx));
}

aead_status aead_hmac(aead_digest_alg alg, const uint8_t *key, size_t key_len,
                      const uint8_t *data, size_t len, uint8_t *mac,
                      size_t mac_cap, size_t *mac_len)
{
    aead_hmac_ctx ctx;
    aead_status st;

    if (mac == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    st = aead_hmac_init(&ctx, alg, key, key_len);
    if (st == AEAD_OK) {
        st = aead_hmac_update(&ctx, data, len);
    }
    if (st == AEAD_OK) {
        st = aead_hmac_final(&ctx, mac, mac_cap, mac_len);
    }
    aead_hmac_clear(&ctx);
    return st;
}

/* ------------------------------------------------------------------ */
/* HKDF (RFC 5869)                                                     */
/* ------------------------------------------------------------------ */

aead_status aead_hkdf_extract(aead_digest_alg alg, const uint8_t *salt,
                              size_t salt_len, const uint8_t *ikm,
                              size_t ikm_len, uint8_t *prk, size_t prk_cap,
                              size_t *prk_len)
{
    size_t need;

    if (prk == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!kdf_alg_usable(alg)) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (ikm == NULL && ikm_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (salt == NULL && salt_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    need = aead_digest_out_bytes(alg);
    if (prk_cap < need) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    /* An absent salt is HashLen zero bytes; HMAC zero-pads a shorter key, so
     * the empty key gives the identical PRK without a temporary buffer. */
    return aead_hmac(alg, salt, salt_len, ikm, ikm_len, prk, prk_cap,
                     prk_len);
}

aead_status aead_hkdf_expand(aead_digest_alg alg, const uint8_t *prk,
                             size_t prk_len, const uint8_t *info,
                             size_t info_len, uint8_t *okm, size_t okm_len)
{
    aead_hmac_ctx ctx;
    uint8_t t[KDF_MAX_DIGEST];
    size_t hash_len;
    size_t off = 0u;
    uint8_t counter = 1u;
    aead_status st;

    if (!kdf_alg_usable(alg)) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (prk == NULL || prk_len == 0u) {
        return (prk == NULL) ? AEAD_ERR_NULL_PTR : AEAD_ERR_INVALID_ARG;
    }
    if (info == NULL && info_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (okm == NULL && okm_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    hash_len = aead_digest_out_bytes(alg);
    if (okm_len > 255u * hash_len) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (okm_len == 0u) {
        return AEAD_OK;
    }

    while (off < okm_len) {
        size_t n;

        st = aead_hmac_init(&ctx, alg, prk, prk_len);
        if (st == AEAD_OK && counter > 1u) {
            st = aead_hmac_update(&ctx, t, hash_len);
        }
        if (st == AEAD_OK) {
            st = aead_hmac_update(&ctx, info, info_len);
        }
        if (st == AEAD_OK) {
            st = aead_hmac_update(&ctx, &counter, 1u);
        }
        if (st == AEAD_OK) {
            st = aead_hmac_final(&ctx, t, sizeof(t), NULL);
        }
        aead_hmac_clear(&ctx);
        if (st != AEAD_OK) {
            aead_secure_zero(t, sizeof(t));
            return st;
        }

        n = okm_len - off;
        if (n > hash_len) {
            n = hash_len;
        }
        memcpy(okm + off, t, n);
        off += n;
        counter = (uint8_t)(counter + 1u);
    }
    aead_secure_zero(t, sizeof(t));
    return AEAD_OK;
}

aead_status aead_hkdf(aead_digest_alg alg, const uint8_t *salt,
                      size_t salt_len, const uint8_t *ikm, size_t ikm_len,
                      const uint8_t *info, size_t info_len, uint8_t *okm,
                      size_t okm_len)
{
    uint8_t prk[KDF_MAX_DIGEST];
    size_t prk_len = 0u;
    aead_status st;

    st = aead_hkdf_extract(alg, salt, salt_len, ikm, ikm_len, prk,
                           sizeof(prk), &prk_len);
    if (st == AEAD_OK) {
        st = aead_hkdf_expand(alg, prk, prk_len, info, info_len, okm, okm_len);
    }
    aead_secure_zero(prk, sizeof(prk));
    return st;
}

/* ------------------------------------------------------------------ */
/* P_hash (RFC 5246 section 5)                                         */
/* ------------------------------------------------------------------ */

/*
 * P_hash(secret, seed) = HMAC(secret, A(1) || seed)
 *                      || HMAC(secret, A(2) || seed) || ...
 * with A(0) = seed and A(i) = HMAC(secret, A(i-1)).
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
        st = aead_hmac_update(&ctx, seed3, seed3_len);
    }
    if (st == AEAD_OK) {
        st = aead_hmac_final(&ctx, g->a, sizeof(g->a), &g->a_len);
    }
    aead_hmac_clear(&ctx);
    if (st == AEAD_OK) {
        g->started = 1;
    }
    return st;
}

static aead_status kdf_pgen_start(kdf_pgen *g, aead_digest_alg alg,
                                  const uint8_t *secret, size_t secret_len,
                                  const char *label, size_t label_len,
                                  const uint8_t *seed, size_t seed_len)
{
    return kdf_pgen_start_ex(g, alg, secret, secret_len,
                              (const uint8_t *)(const void *)label, label_len,
                              seed, seed_len, NULL, 0u, NULL, 0u);
}

/* Writes the next hash_len-byte block of the stream. */
static aead_status kdf_pgen_next(kdf_pgen *g, uint8_t *blk, size_t *blk_len)
{
    aead_hmac_ctx ctx;
    aead_status st;

    if (g->started == 0) {
        return AEAD_ERR_STATE;
    }
    st = aead_hmac_init(&ctx, g->alg, g->secret, g->secret_len);
    if (st == AEAD_OK) {
        st = aead_hmac_update(&ctx, g->a, g->a_len);
    }
    if (st == AEAD_OK) {
        st = aead_hmac_update(&ctx, g->label, g->label_len);
    }
    if (st == AEAD_OK) {
        st = aead_hmac_update(&ctx, g->seed, g->seed_len);
    }
    if (st == AEAD_OK && g->seed2_len != 0u) {
        st = aead_hmac_update(&ctx, g->seed2, g->seed2_len);
    }
    if (st == AEAD_OK && g->seed3_len != 0u) {
        st = aead_hmac_update(&ctx, g->seed3, g->seed3_len);
    }
    if (st == AEAD_OK) {
        st = aead_hmac_final(&ctx, blk, KDF_MAX_DIGEST, blk_len);
    }
    aead_hmac_clear(&ctx);
    if (st != AEAD_OK) {
        return st;
    }

    /* A(i+1) = HMAC(secret, A(i)). */
    st = aead_hmac_init(&ctx, g->alg, g->secret, g->secret_len);
    if (st == AEAD_OK) {
        st = aead_hmac_update(&ctx, g->a, g->a_len);
    }
    if (st == AEAD_OK) {
        st = aead_hmac_final(&ctx, g->a, sizeof(g->a), &g->a_len);
    }
    aead_hmac_clear(&ctx);
    return st;
}

static aead_status kdf_check_prf_args(aead_digest_alg alg, const uint8_t *secret,
                                      size_t secret_len, const char *label,
                                      const uint8_t *seed, size_t seed_len,
                                      uint8_t *out, size_t out_len)
{
    if (!kdf_alg_usable(alg)) {
        return AEAD_ERR_INVALID_ARG;
    }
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
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* TLS 1.2 PRF (RFC 5246 section 5)                                    */
/* ------------------------------------------------------------------ */

/* Forward declaration: defined with the TLS 1.2 key-schedule block below, so
 * the RFC 5705 exporter can pass an opaque label of explicit length. */
static aead_status kdf_tls12_prf_label(aead_digest_alg alg,
                                       const uint8_t *secret, size_t secret_len,
                                       const uint8_t *label, size_t label_len,
                                       const uint8_t *seed, size_t seed_len,
                                       uint8_t *out, size_t out_len);

aead_status aead_tls12_prf(aead_digest_alg alg, const uint8_t *secret,
                            size_t secret_len, const char *label,
                            const uint8_t *seed, size_t seed_len, uint8_t *out,
                            size_t out_len)
{
    aead_status st;

    st = kdf_check_prf_args(alg, secret, secret_len, label, seed, seed_len,
                            out, out_len);
    if (st != AEAD_OK) {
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

            st = kdf_pgen_next(&md5, m + i * 16u, &got);
        }
        for (i = 0u; i < 4u && st == AEAD_OK; i++) {
            size_t got = 0u;

            st = kdf_pgen_next(&sha1, s + i * 20u, &got);
        }
        if (st != AEAD_OK) {
            break;
        }
        for (i = 0u; i < KDF_TLS10_CHUNK; i++) {
            chunk[i] = (uint8_t)(m[i] ^ s[i]);
        }
        n = out_len - off;
        if (n > KDF_TLS10_CHUNK) {
            n = KDF_TLS10_CHUNK;
        }
        memcpy(out + off, chunk, n);
        off += n;
    }

    aead_secure_zero(&md5, sizeof(md5));
    aead_secure_zero(&sha1, sizeof(sha1));
    aead_secure_zero(m, sizeof(m));
    aead_secure_zero(s, sizeof(s));
    aead_secure_zero(chunk, sizeof(chunk));
    return st;
}

/* ------------------------------------------------------------------ */
/* TLS 1.3 key schedule helpers (RFC 8446 section 7.1)                 */
/* ------------------------------------------------------------------ */

/* HkdfLabel = uint16 Length || uint8(7 + label) || "tls13 " || label
 *           || uint8(context_len) || context                                  */
#define KDF_TLS13_PREFIX     "tls13 "
#define KDF_TLS13_PREFIX_LEN 6u
#define KDF_TLS13_INFO_MAX   (2u + 1u + 255u + 1u + 255u)   /* 514 */
#define KDF_TLS13_LABEL_MAX  249u   /* 6 + 249 == 255 */
#define KDF_TLS13_LEN_MAX    65535u

aead_status aead_tls13_hkdf_expand_label(aead_digest_alg alg,
                                         const uint8_t *secret,
                                         size_t secret_len, const char *label,
                                         const uint8_t *context,
                                         size_t context_len, uint8_t *out,
                                         size_t out_len)
{
    uint8_t info[KDF_TLS13_INFO_MAX];
    size_t label_len;
    size_t full_len;
    size_t off = 0u;
    aead_status st;

    if (!kdf_alg_usable(alg)) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (secret == NULL || label == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (context == NULL && context_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (out == NULL && out_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (secret_len == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    label_len = strlen(label);
    if (label_len == 0u || label_len > KDF_TLS13_LABEL_MAX) {
        return (label_len == 0u) ? AEAD_ERR_INVALID_ARG
                                 : AEAD_ERR_LENGTH_LIMIT;
    }
    if (context_len > 255u) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (out_len > KDF_TLS13_LEN_MAX) {
        return AEAD_ERR_LENGTH_LIMIT;
    }

    full_len = KDF_TLS13_PREFIX_LEN + label_len;
    info[off++] = (uint8_t)(out_len >> 8);
    info[off++] = (uint8_t)(out_len & 0xffu);
    info[off++] = (uint8_t)full_len;
    memcpy(info + off, KDF_TLS13_PREFIX, KDF_TLS13_PREFIX_LEN);
    off += KDF_TLS13_PREFIX_LEN;
    memcpy(info + off, label, label_len);
    off += label_len;
    info[off++] = (uint8_t)context_len;
    if (context_len != 0u) {
        memcpy(info + off, context, context_len);
        off += context_len;
    }

    st = aead_hkdf_expand(alg, secret, secret_len, info, off, out, out_len);
    aead_secure_zero(info, sizeof(info));
    return st;
}

aead_status aead_tls13_derive_secret(aead_digest_alg alg,
                                     const uint8_t *secret, size_t secret_len,
                                     const char *label,
                                     const uint8_t *transcript_hash,
                                     size_t hash_len, uint8_t *out,
                                     size_t out_len)
{
    if (!kdf_alg_usable(alg)) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (transcript_hash == NULL && hash_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    /*
     * RFC 8446 section 7.1: the context of Derive-Secret is Transcript-Hash,
     * whose length is exactly Hash.length for the chosen hash.  A different
     * length cannot be a valid transcript hash, so reject it rather than
     * silently deriving a secret that no peer will agree with.
     */
    if (hash_len != aead_digest_out_bytes(alg)) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    return aead_tls13_hkdf_expand_label(alg, secret, secret_len, label,
                                        transcript_hash, hash_len, out,
                                        out_len);
}

aead_status aead_tls13_early_secret(aead_digest_alg alg, const uint8_t *psk,
                                    size_t psk_len, uint8_t *out)
{
    size_t hash_len;
    size_t got = 0u;
    uint8_t zeros[KDF_MAX_DIGEST];
    aead_status st;

    if (!kdf_alg_usable(alg)) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (psk == NULL && psk_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    hash_len = aead_digest_out_bytes(alg);
    /*
     * RFC 8446 section 7.1:
     *   Early Secret = HKDF-Extract(0, PSK)
     * where "0" is a string of Hash.length zero bytes and, when no PSK is
     * configured, PSK itself is also Hash.length zero bytes.  Passing an empty
     * IKM (psk == NULL, psk_len == 0) is NOT the same thing: HMAC(key, "") and
     * HMAC(key, 0x00 * 32) differ, and the former produces a wrong early
     * secret, which then poisons every later stage.
     */
    if (psk == NULL || psk_len == 0u) {
        memset(zeros, 0, sizeof(zeros));
        st = aead_hkdf_extract(alg, zeros, hash_len, zeros, hash_len, out,
                               hash_len, &got);
    } else {
        st = aead_hkdf_extract(alg, NULL, 0u, psk, psk_len, out, hash_len,
                               &got);
    }
    return st;
}

aead_status aead_tls13_handshake_secret(aead_digest_alg alg,
                                        const uint8_t *early,
                                        const uint8_t *shared,
                                        size_t shared_len, uint8_t *out)
{
    uint8_t derived[KDF_MAX_DIGEST];
    uint8_t empty_hash[KDF_MAX_DIGEST];
    size_t empty_len = 0u;
    size_t hash_len;
    size_t got = 0u;
    aead_status st;

    if (!kdf_alg_usable(alg)) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (early == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (shared == NULL && shared_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    hash_len = aead_digest_out_bytes(alg);

    /*
     * RFC 8446 section 7.1 defines
     *   Derive-Secret(Secret, Label, Messages) =
     *       HKDF-Expand-Label(Secret, Label, Transcript-Hash(Messages), Hash.length)
     * so the context passed to HKDF-Expand-Label is always a HASH, never the
     * raw messages.  For the empty transcript -- which is what the
     * "derived" step uses -- the context is Hash("") of Hash.length bytes,
     * NOT a zero-length context.  Passing NULL/0 here was the bug: it made
     * every handshake secret wrong from the second step onward while the
     * early secret (which has no such step) still matched.
     */
    st = aead_digest(alg, NULL, 0u, empty_hash, sizeof(empty_hash),
                          &empty_len);
    if (st != AEAD_OK || empty_len != hash_len) {
        aead_secure_zero(derived, sizeof(derived));
        return (st != AEAD_OK) ? st : AEAD_ERR_INTERNAL;
    }

    st = aead_tls13_derive_secret(alg, early, hash_len, "derived",
                                  empty_hash, hash_len, derived, hash_len);
    if (st == AEAD_OK) {
        st = aead_hkdf_extract(alg, derived, hash_len, shared, shared_len, out,
                               hash_len, &got);
    }
    aead_secure_zero(derived, sizeof(derived));
    return st;
}

aead_status aead_tls13_master_secret(aead_digest_alg alg,
                                     const uint8_t *handshake, uint8_t *out)
{
    uint8_t derived[KDF_MAX_DIGEST];
    uint8_t zeros[KDF_MAX_DIGEST];
    uint8_t empty_hash[KDF_MAX_DIGEST];
    size_t empty_len = 0u;
    size_t hash_len;
    size_t got = 0u;
    aead_status st;

    if (!kdf_alg_usable(alg)) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (handshake == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    hash_len = aead_digest_out_bytes(alg);
    memset(zeros, 0, sizeof(zeros));

    /*
     * Same rule as the handshake step: the context is Transcript-Hash("") for
     * the empty transcript, not a zero-length context.  See the longer comment
     * in aead_tls13_handshake_secret().
     */
    st = aead_digest(alg, NULL, 0u, empty_hash, sizeof(empty_hash),
                          &empty_len);
    if (st != AEAD_OK || empty_len != hash_len) {
        aead_secure_zero(derived, sizeof(derived));
        return (st != AEAD_OK) ? st : AEAD_ERR_INTERNAL;
    }

    st = aead_tls13_derive_secret(alg, handshake, hash_len, "derived",
                                  empty_hash, hash_len, derived, hash_len);
    if (st == AEAD_OK) {
        st = aead_hkdf_extract(alg, derived, hash_len, zeros, hash_len, out,
                               hash_len, &got);
    }
    aead_secure_zero(derived, sizeof(derived));
    aead_secure_zero(zeros, sizeof(zeros));
    return st;
}

aead_status aead_tls13_traffic_keys(aead_digest_alg alg, const uint8_t *secret,
                                    const char *key_log_label, uint8_t *key,
                                    size_t key_len, uint8_t *iv, size_t iv_len)
{
    const char *label = (key_log_label != NULL) ? key_log_label : "key";
    size_t hash_len;
    aead_status st;

    if (!kdf_alg_usable(alg)) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (secret == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (key == NULL && key_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (iv == NULL && iv_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    hash_len = aead_digest_out_bytes(alg);

    st = aead_tls13_hkdf_expand_label(alg, secret, hash_len, label, NULL, 0u,
                                      key, key_len);
    if (st == AEAD_OK) {
        st = aead_tls13_hkdf_expand_label(alg, secret, hash_len, "iv", NULL, 0u,
                                          iv, iv_len);
    }
    return st;
}

/* ------------------------------------------------------------------ */
/* TLS 1.3 schedule state machine                                      */
/* ------------------------------------------------------------------ */

aead_status aead_tls13_schedule_init(aead_tls13_key_schedule *sched,
                                     aead_digest_alg alg, const uint8_t *psk,
                                     size_t psk_len)
{
    kdf_sched_hdr *h;
    size_t hash_len;
    aead_status st;

    if (sched == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!kdf_alg_usable(alg)) {
        return AEAD_ERR_INVALID_ARG;
    }
    memset(sched, 0, sizeof(*sched));
    hash_len = aead_digest_out_bytes(alg);
    if (hash_len > KDF_SCHED_SECRET_MAX) {
        return AEAD_ERR_INVALID_ARG;
    }
    h = kdf_sched_hdr_of(sched);
    h->magic = KDF_SCHED_MAGIC;
    h->alg = (uint8_t)alg;
    h->stage = (uint8_t)AEAD_TLS13_STAGE_EARLY;
    h->reached = 1u << (unsigned)AEAD_TLS13_STAGE_EARLY;

    st = aead_tls13_early_secret(alg, psk, psk_len, kdf_sched_secret(sched));
    if (st != AEAD_OK) {
        aead_secure_zero(sched, sizeof(*sched));
    }
    return st;
}

aead_status aead_tls13_schedule_handshake(aead_tls13_key_schedule *sched,
                                          const uint8_t *shared,
                                          size_t shared_len)
{
    kdf_sched_hdr *h;
    uint8_t next[KDF_SCHED_SECRET_MAX];
    size_t hash_len;
    aead_status st;

    if (sched == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    h = kdf_sched_hdr_of(sched);
    if (h->magic != KDF_SCHED_MAGIC) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (h->stage != (uint8_t)AEAD_TLS13_STAGE_EARLY) {
        return AEAD_ERR_STATE;
    }
    if (shared == NULL && shared_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    hash_len = aead_digest_out_bytes((aead_digest_alg)h->alg);

    st = aead_tls13_handshake_secret((aead_digest_alg)h->alg,
                                     kdf_sched_secret(sched), shared,
                                     shared_len, next);
    if (st == AEAD_OK) {
        memcpy(kdf_sched_secret(sched), next, hash_len);
        h->stage = (uint8_t)AEAD_TLS13_STAGE_HANDSHAKE;
        h->reached = (uint8_t)(h->reached
                               | (1u << (unsigned)AEAD_TLS13_STAGE_HANDSHAKE));
    }
    aead_secure_zero(next, sizeof(next));
    return st;
}

aead_status aead_tls13_schedule_master(aead_tls13_key_schedule *sched)
{
    kdf_sched_hdr *h;
    uint8_t next[KDF_SCHED_SECRET_MAX];
    size_t hash_len;
    aead_status st;

    if (sched == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    h = kdf_sched_hdr_of(sched);
    if (h->magic != KDF_SCHED_MAGIC) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (h->stage != (uint8_t)AEAD_TLS13_STAGE_HANDSHAKE) {
        return AEAD_ERR_STATE;
    }
    hash_len = aead_digest_out_bytes((aead_digest_alg)h->alg);

    st = aead_tls13_master_secret((aead_digest_alg)h->alg,
                                  kdf_sched_secret(sched), next);
    if (st == AEAD_OK) {
        memcpy(kdf_sched_secret(sched), next, hash_len);
        h->stage = (uint8_t)AEAD_TLS13_STAGE_MASTER;
        h->reached = (uint8_t)(h->reached
                               | (1u << (unsigned)AEAD_TLS13_STAGE_MASTER));
    }
    aead_secure_zero(next, sizeof(next));
    return st;
}

aead_status aead_tls13_schedule_secret(const aead_tls13_key_schedule *sched,
                                       aead_tls13_stage stage, uint8_t *out,
                                       size_t out_cap, size_t *out_len)
{
    const kdf_sched_hdr *h;
    size_t hash_len;
    unsigned bit;

    if (sched == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    h = (const kdf_sched_hdr *)(const void *)sched->opaque;
    if (h->magic != KDF_SCHED_MAGIC) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if ((unsigned)stage > (unsigned)AEAD_TLS13_STAGE_MASTER) {
        return AEAD_ERR_INVALID_ARG;
    }
    bit = 1u << (unsigned)stage;
    if ((h->reached & bit) == 0u) {
        return AEAD_ERR_STATE;
    }
    if ((unsigned)h->stage != (unsigned)stage) {
        /* Only the newest secret is retained; an older stage has been
         * overwritten by the derivation that followed it. */
        return AEAD_ERR_STATE;
    }
    hash_len = aead_digest_out_bytes((aead_digest_alg)h->alg);
    if (out_cap < hash_len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    memcpy(out, sched->opaque + KDF_SCHED_OFF_SECRET, hash_len);
    if (out_len != NULL) {
        *out_len = hash_len;
    }
    return AEAD_OK;
}

void aead_tls13_schedule_clear(aead_tls13_key_schedule *sched)
{
    if (sched == NULL) {
        return;
    }
    aead_secure_zero(sched, sizeof(*sched));
}

/* ================================================================== */
/* TLS 1.2 PRF with an explicit label length (RFC 5705)               */
/* ================================================================== */

static aead_status kdf_tls12_prf_label(aead_digest_alg alg,
                                       const uint8_t *secret, size_t secret_len,
                                       const uint8_t *label, size_t label_len,
                                       const uint8_t *seed, size_t seed_len,
                                       uint8_t *out, size_t out_len)
{
    kdf_pgen g;
    uint8_t blk[KDF_MAX_DIGEST];
    size_t blk_len = 0u;
    size_t off = 0u;
    aead_status st;

    if (!kdf_alg_usable(alg)) {
        return AEAD_ERR_INVALID_ARG;
    }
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
    if (label_len > 255u) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (out_len == 0u) {
        return AEAD_OK;
    }
    st = kdf_pgen_start(&g, alg, secret, secret_len,
                        (const char *)(const void *)label, label_len, seed,
                        seed_len);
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
    return st;
}

/* ================================================================== */
/* TLS 1.2 key schedule (RFC 5246 s.6.3, s.8.1)                       */
/* ================================================================== */

aead_status aead_tls12_master_secret(aead_digest_alg alg,
                                     const uint8_t *premaster_secret,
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
    return kdf_tls12_prf_label(alg, premaster_secret, premaster_secret_len,
                               (const uint8_t *)(const void *)"master secret",
                               13u, seed, sizeof(seed), out,
                               AEAD_TLS12_MASTER_SECRET_BYTES);
}

aead_status aead_tls12_key_block(aead_digest_alg alg,
                                 const uint8_t master_secret[48],
                                 const uint8_t client_random[32],
                                 const uint8_t server_random[32],
                                 uint8_t *out, size_t out_len)
{
    uint8_t seed[2u * AEAD_TLS12_RANDOM_BYTES];

    if (master_secret == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (client_random == NULL || server_random == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (out == NULL && out_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    /* RFC 5246 s.6.3: server_random FIRST, then client_random. */
    memcpy(seed, server_random, AEAD_TLS12_RANDOM_BYTES);
    memcpy(seed + AEAD_TLS12_RANDOM_BYTES, client_random,
           AEAD_TLS12_RANDOM_BYTES);
    return kdf_tls12_prf_label(alg, master_secret,
                               AEAD_TLS12_MASTER_SECRET_BYTES,
                               (const uint8_t *)(const void *)"key expansion",
                               13u, seed, sizeof(seed), out, out_len);
}

aead_status aead_tls12_finished(aead_digest_alg alg,
                                const uint8_t master_secret[48], int is_client,
                                const uint8_t *handshake_hash,
                                size_t handshake_hash_len, uint8_t out[12])
{
    const char *label = (is_client != 0) ? "client finished"
                                         : "server finished";

    if (master_secret == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (handshake_hash == NULL && handshake_hash_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    return kdf_tls12_prf_label(alg, master_secret,
                               AEAD_TLS12_MASTER_SECRET_BYTES,
                               (const uint8_t *)(const void *)label, 15u,
                               handshake_hash, handshake_hash_len, out,
                               AEAD_TLS12_VERIFY_DATA_BYTES);
}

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
/* TLS 1.3 Finished and exporter (RFC 8446 s.4.4.3, s.7.5)            */
/* ================================================================== */

aead_status aead_tls13_finished_key(aead_digest_alg alg,
                                    const uint8_t *base_secret,
                                    size_t base_secret_len, uint8_t *out,
                                    size_t out_len)
{
    size_t hash_len;

    if (base_secret == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (out == NULL && out_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    hash_len = aead_digest_out_bytes(alg);
    if (hash_len == 0u || out_len != hash_len) {
        return AEAD_ERR_INVALID_ARG;
    }
    return aead_tls13_hkdf_expand_label(alg, base_secret, base_secret_len,
                                        "finished", NULL, 0u, out, out_len);
}

aead_status aead_tls13_finished(aead_digest_alg alg,
                                const uint8_t *finished_key,
                                size_t finished_key_len,
                                const uint8_t *transcript_hash,
                                size_t transcript_hash_len, uint8_t *out,
                                size_t out_len)
{
    size_t got = 0u;
    size_t hash_len;

    if (finished_key == NULL || transcript_hash == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (out == NULL && out_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    hash_len = aead_digest_out_bytes(alg);
    if (hash_len == 0u || out_len != hash_len
        || finished_key_len != hash_len
        || transcript_hash_len != hash_len) {
        return AEAD_ERR_INVALID_ARG;
    }
    return aead_hmac(alg, finished_key, finished_key_len, transcript_hash,
                     transcript_hash_len, out, out_len, &got);
}

aead_status aead_tls13_exporter(aead_digest_alg alg,
                                const uint8_t *exporter_secret,
                                size_t exporter_secret_len,
                                const char *label, const uint8_t *context,
                                size_t context_len, uint8_t *out,
                                size_t out_len)
{
    uint8_t exportsecret[64];
    uint8_t hash[64];
    size_t hash_len;
    size_t hash_got = 0u;
    aead_status rc;

    if (exporter_secret == NULL || label == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (context == NULL && context_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (out == NULL && out_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    hash_len = aead_digest_out_bytes(alg);
    if (hash_len == 0u || hash_len > sizeof(exportsecret)) {
        return AEAD_ERR_INVALID_ARG;
    }

    /*
     * RFC 8446 section 7.5:
     *   TLS-Exporter(label, context_value, key_length) =
     *       HKDF-Expand-Label(Derive-Secret(Secret, label, ""),
     *                         "exporter", Hash(context_value), key_length)
     * Step 1: Derive-Secret(Secret, label, "") has Hash("") as its context.
     * An absent context and an empty context are the same (RFC 8446 s.7.5).
     */
    rc = aead_digest(alg, NULL, 0u, hash, sizeof(hash), &hash_got);
    if (rc != AEAD_OK || hash_got != hash_len) {
        return (rc != AEAD_OK) ? rc : AEAD_ERR_INTERNAL;
    }
    rc = aead_tls13_hkdf_expand_label(alg, exporter_secret,
                                      exporter_secret_len, label, hash,
                                      hash_len, exportsecret, hash_len);
    if (rc != AEAD_OK) {
        return rc;
    }
    /* Step 2: Hash(context_value) as the context of the "exporter" label. */
    rc = aead_digest(alg, context, context_len, hash, sizeof(hash), &hash_got);
    if (rc != AEAD_OK || hash_got != hash_len) {
        aead_secure_zero(exportsecret, sizeof(exportsecret));
        return (rc != AEAD_OK) ? rc : AEAD_ERR_INTERNAL;
    }
    rc = aead_tls13_hkdf_expand_label(alg, exportsecret, hash_len, "exporter",
                                      hash, hash_len, out, out_len);
    aead_secure_zero(exportsecret, sizeof(exportsecret));
    return rc;
}
