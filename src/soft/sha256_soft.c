/*
 * sha256_soft.c -- portable SHA-256 (FIPS 180-4), HMAC-SHA256 (RFC 2104) and
 * HKDF-SHA256 (RFC 5869).
 *
 * The compression function is the plain 64-round form: no SHA-NI, no
 * message-schedule table beyond the 64-word W array, no secret-dependent
 * branch.  The three APIs are layered here because they share the same block
 * function and the library must not depend on a second hash implementation.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Compression function                                                */
/* ------------------------------------------------------------------ */

static const uint32_t aead_sha256_k[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,
    0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
    0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
    0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
    0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
    0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u,
    0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u,
    0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
    0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

static const uint32_t aead_sha256_iv[8] = {
    0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
    0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
};

static uint32_t aead_rotr32(uint32_t x, unsigned n)
{
    return (x >> n) | (x << (32u - n));
}

/* Exported so the generic digest layer (aead_digest.h) can share this portable
 * compression function instead of carrying a second copy. */
void aead_sha256_compress(uint32_t state[8], const uint8_t block[64]);
void aead_sha256_compress_bulk(uint32_t state[8], const uint8_t *data,
                               size_t nblocks);

/*
 * The schedule lives in a caller-provided array so the bulk entry point can
 * reuse one buffer for a whole run and wipe it once, instead of paying a
 * volatile byte-store pass over 256 bytes per 64-byte block.
 */
static void aead_sha256_block(uint32_t state[8], const uint8_t block[64],
                              uint32_t w[64])
{
    uint32_t a;
    uint32_t b;
    uint32_t c;
    uint32_t d;
    uint32_t e;
    uint32_t f;
    uint32_t g;
    uint32_t h;
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        w[i] = aead_load_be32(block + 4u * i);
    }
    for (i = 16u; i < 64u; i++) {
        uint32_t s0 = aead_rotr32(w[i - 15u], 7u) ^
                      aead_rotr32(w[i - 15u], 18u) ^ (w[i - 15u] >> 3);
        uint32_t s1 = aead_rotr32(w[i - 2u], 17u) ^
                      aead_rotr32(w[i - 2u], 19u) ^ (w[i - 2u] >> 10);

        w[i] = w[i - 16u] + s0 + w[i - 7u] + s1;
    }

    a = state[0];
    b = state[1];
    c = state[2];
    d = state[3];
    e = state[4];
    f = state[5];
    g = state[6];
    h = state[7];

    for (i = 0u; i < 64u; i++) {
        uint32_t s1 = aead_rotr32(e, 6u) ^ aead_rotr32(e, 11u) ^
                      aead_rotr32(e, 25u);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t t1 = h + s1 + ch + aead_sha256_k[i] + w[i];
        uint32_t s0 = aead_rotr32(a, 2u) ^ aead_rotr32(a, 13u) ^
                      aead_rotr32(a, 22u);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = s0 + maj;

        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
    state[5] += f;
    state[6] += g;
    state[7] += h;
}

void aead_sha256_compress(uint32_t state[8], const uint8_t block[64])
{
    uint32_t w[64];

    aead_sha256_block(state, block, w);
    aead_secure_zero(w, sizeof(w));
}

void aead_sha256_compress_bulk(uint32_t state[8], const uint8_t *data,
                               size_t nblocks)
{
    uint32_t w[64];
    size_t b;

    for (b = 0u; b < nblocks; b++) {
        aead_sha256_block(state, data + 64u * b, w);
    }
    aead_secure_zero(w, sizeof(w));
}

/* ------------------------------------------------------------------ */
/* Private context layout                                              */
/* ------------------------------------------------------------------ */

/*
 * AEAD_SHA256_CTX_BYTES (192) is the published size:
 *   0   16  header
 *   16  32  state
 *   48   8  bit counter
 *   56 128  block buffer (only the first 64 bytes are used by this path; the
 *           second 64 are reserved for the SHA-NI two-block path)
 *   184  8  pad
 *
 * Buffering is per 64-byte block, so the buffer offset never exceeds 64: the
 * 128-byte area is a capacity, not a block size.
 */
#define AEAD_SHA_OFF_STATE  16u
#define AEAD_SHA_OFF_COUNT  48u
#define AEAD_SHA_OFF_BUF    56u
#define AEAD_SHA_BUF_BYTES  128u
#define AEAD_SHA_BLOCK      64u

/*
 * The SHA-256 state is manipulated through a raw byte base, never through a
 * cast to aead_sha256_ctx.  An HMAC context embeds two SHA-256 states at
 * offsets 16 and 208, so a typed pointer there would be misaligned with respect
 * to the 64-byte alignment the public type declares; UBSan flags exactly that.
 * Working on bytes keeps the layout free of that requirement.
 */
static uint32_t aead_sha_get_state(const uint8_t *base, unsigned i)
{
    return aead_load_be32(base + AEAD_SHA_OFF_STATE + 4u * i);
}

static void aead_sha_set_state(uint8_t *base, unsigned i, uint32_t v)
{
    aead_store_be32(base + AEAD_SHA_OFF_STATE + 4u * i, v);
}

static uint64_t aead_sha_get_count(const uint8_t *base)
{
    return aead_load_be64(base + AEAD_SHA_OFF_COUNT);
}

static void aead_sha_set_count(uint8_t *base, uint64_t v)
{
    aead_store_be64(base + AEAD_SHA_OFF_COUNT, v);
}

/* Internal entry points that take the raw byte base of a SHA-256 state. */
static aead_status aead_sha_init_at(uint8_t *base);
static aead_status aead_sha_update_at(uint8_t *base, const uint8_t *data,
                                      size_t len);
static aead_status aead_sha_final_at(uint8_t *base, uint8_t out[32]);

/* ------------------------------------------------------------------ */
/* SHA-256 API                                                         */
/* ------------------------------------------------------------------ */

static aead_status aead_sha_init_at(uint8_t *base)
{
    unsigned i;

    memset(base, 0, (size_t)AEAD_SHA256_CTX_BYTES);
    aead_hdr_init(base, AEAD_CTX_KIND_SHA256, AEAD_CIPHER_NONE,
                  AEAD_BACKEND_SOFT, 0u, 0u, 0u);
    for (i = 0u; i < 8u; i++) {
        aead_sha_set_state(base, i, aead_sha256_iv[i]);
    }
    aead_sha_set_count(base, 0u);
    return AEAD_OK;
}

/* Absorb one buffered block. */
static void aead_sha_flush(uint8_t *base)
{
    uint32_t state[8];
    unsigned i;

    for (i = 0u; i < 8u; i++) {
        state[i] = aead_sha_get_state(base, i);
    }
    aead_sha256_compress(state, base + AEAD_SHA_OFF_BUF);
    for (i = 0u; i < 8u; i++) {
        aead_sha_set_state(base, i, state[i]);
    }
    aead_secure_zero(state, sizeof(state));
}

static aead_status aead_sha_update_at(uint8_t *base, const uint8_t *data,
                                      size_t len)
{
    uint64_t count;
    size_t buffered;
    size_t off = 0u;

    if (data == NULL && len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(base, AEAD_CTX_KIND_SHA256)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if ((unsigned)((const aead_hdr *)(const void *)base)->state !=
        (unsigned)AEAD_STATE_READY) {
        return AEAD_ERR_STATE;
    }

    count = aead_sha_get_count(base);
    buffered = (size_t)((count >> 3) % AEAD_SHA_BLOCK);

    while (off < len) {
        size_t n = AEAD_SHA_BLOCK - buffered;

        if (n > len - off) {
            n = len - off;
        }
        memcpy(base + AEAD_SHA_OFF_BUF + buffered, data + off, n);
        buffered += n;
        off += n;
        count += (uint64_t)n << 3;

        if (buffered == AEAD_SHA_BLOCK) {
            aead_sha_flush(base);
            buffered = 0u;
        }
    }

    aead_sha_set_count(base, count);
    return AEAD_OK;
}

static aead_status aead_sha_final_at(uint8_t *base, uint8_t out[32])
{
    uint64_t count;
    size_t buffered;
    uint8_t *buf;
    unsigned i;

    if (!aead_hdr_valid(base, AEAD_CTX_KIND_SHA256)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if ((unsigned)((const aead_hdr *)(const void *)base)->state !=
        (unsigned)AEAD_STATE_READY) {
        return AEAD_ERR_STATE;
    }

    count = aead_sha_get_count(base);
    buffered = (size_t)((count >> 3) % AEAD_SHA_BLOCK);
    buf = base + AEAD_SHA_OFF_BUF;

    buf[buffered] = 0x80u;
    buffered++;
    if (buffered > AEAD_SHA_BLOCK - 8u) {
        while (buffered < AEAD_SHA_BLOCK) {
            buf[buffered] = 0u;
            buffered++;
        }
        aead_sha_flush(base);
        buffered = 0u;
    }
    while (buffered < AEAD_SHA_BLOCK - 8u) {
        buf[buffered] = 0u;
        buffered++;
    }
    aead_store_be64(buf + AEAD_SHA_BLOCK - 8u, count);
    aead_sha_flush(base);

    for (i = 0u; i < 8u; i++) {
        aead_store_be32(out + 4u * i, aead_sha_get_state(base, i));
    }
    ((aead_hdr *)(void *)base)->state = (uint8_t)AEAD_STATE_FINAL;
    return AEAD_OK;
}

aead_status aead_sha256_init(aead_sha256_ctx *ctx)
{
    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    return aead_sha_init_at(ctx->opaque);
}

aead_status aead_sha256_update(aead_sha256_ctx *ctx, const uint8_t *data,
                               size_t len)
{
    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    return aead_sha_update_at(ctx->opaque, data, len);
}

aead_status aead_sha256_final(aead_sha256_ctx *ctx,
                              uint8_t out[AEAD_SHA256_DIGEST_BYTES])
{
    if (ctx == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    return aead_sha_final_at(ctx->opaque, out);
}

void aead_sha256_clear(aead_sha256_ctx *ctx)
{
    if (ctx == NULL) {
        return;
    }
    aead_secure_zero(ctx, sizeof(*ctx));
}

aead_status aead_sha256(const uint8_t *data, size_t len,
                        uint8_t out[AEAD_SHA256_DIGEST_BYTES])
{
    aead_sha256_ctx ctx;
    aead_status st;

    if (out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    st = aead_sha256_init(&ctx);
    if (st == AEAD_OK) {
        st = aead_sha256_update(&ctx, data, len);
    }
    if (st == AEAD_OK) {
        st = aead_sha256_final(&ctx, out);
    }
    aead_sha256_clear(&ctx);
    return st;
}

/* ------------------------------------------------------------------ */
/* HMAC-SHA256 (RFC 2104)                                              */
/* ------------------------------------------------------------------ */

/*
 * AEAD_HMAC_SHA256_CTX_BYTES (448):
 *   0   16  header
 *   16 192  inner SHA-256
 *   208 192  outer SHA-256 (pre-seeded with opad)
 *   400  48  pad
 */
#define AEAD_HMAC_OFF_INNER 16u
#define AEAD_HMAC_OFF_OUTER 208u

/*
 * The embedded states are addressed by their byte base, not through an
 * aead_sha256_ctx pointer: that type is declared with 64-byte alignment, and an
 * object at offset 16 or 208 of the HMAC context does not satisfy it.
 */
#define AEAD_HMAC_INNER(ctx) ((ctx)->opaque + AEAD_HMAC_OFF_INNER)
#define AEAD_HMAC_OUTER(ctx) ((ctx)->opaque + AEAD_HMAC_OFF_OUTER)

aead_status aead_hmac_sha256_init(aead_hmac_sha256_ctx *ctx,
                                  const uint8_t *key, size_t key_len)
{
    uint8_t pad[AEAD_SHA256_BLOCK_BYTES];
    uint8_t khash[AEAD_SHA256_DIGEST_BYTES];
    const uint8_t *k = key;
    size_t klen = key_len;
    aead_status st;
    unsigned i;

    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (key == NULL && key_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }

    memset(ctx, 0, sizeof(*ctx));
    aead_hdr_init(ctx, AEAD_CTX_KIND_HMAC_SHA256, AEAD_CIPHER_NONE,
                  AEAD_BACKEND_SOFT, 0u, 0u, 0u);

    if (klen > AEAD_SHA256_BLOCK_BYTES) {
        st = aead_sha256(k, klen, khash);
        if (st != AEAD_OK) {
            aead_secure_zero(ctx, sizeof(*ctx));
            return st;
        }
        k = khash;
        klen = AEAD_SHA256_DIGEST_BYTES;
    }

    st = aead_sha_init_at(AEAD_HMAC_INNER(ctx));
    if (st != AEAD_OK) {
        aead_secure_zero(ctx, sizeof(*ctx));
        return st;
    }
    st = aead_sha_init_at(AEAD_HMAC_OUTER(ctx));
    if (st != AEAD_OK) {
        aead_secure_zero(ctx, sizeof(*ctx));
        return st;
    }

    for (i = 0u; i < AEAD_SHA256_BLOCK_BYTES; i++) {
        pad[i] = (uint8_t)((i < klen ? k[i] : 0u) ^ 0x36u);
    }
    st = aead_sha_update_at(AEAD_HMAC_INNER(ctx), pad, sizeof(pad));
    if (st == AEAD_OK) {
        for (i = 0u; i < AEAD_SHA256_BLOCK_BYTES; i++) {
            pad[i] = (uint8_t)((i < klen ? k[i] : 0u) ^ 0x5cu);
        }
        st = aead_sha_update_at(AEAD_HMAC_OUTER(ctx), pad, sizeof(pad));
    }

    aead_secure_zero(pad, sizeof(pad));
    aead_secure_zero(khash, sizeof(khash));
    if (st != AEAD_OK) {
        aead_secure_zero(ctx, sizeof(*ctx));
    }
    return st;
}

aead_status aead_hmac_sha256_update(aead_hmac_sha256_ctx *ctx,
                                    const uint8_t *data, size_t len)
{
    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(ctx, AEAD_CTX_KIND_HMAC_SHA256)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if ((unsigned)AEAD_HDR_OF(ctx)->state != (unsigned)AEAD_STATE_READY) {
        return AEAD_ERR_STATE;
    }
    return aead_sha_update_at(AEAD_HMAC_INNER(ctx), data, len);
}

aead_status aead_hmac_sha256_final(aead_hmac_sha256_ctx *ctx,
                                   uint8_t out[AEAD_SHA256_DIGEST_BYTES])
{
    uint8_t inner[AEAD_SHA256_DIGEST_BYTES];
    aead_status st;

    if (ctx == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(ctx, AEAD_CTX_KIND_HMAC_SHA256)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if ((unsigned)AEAD_HDR_OF(ctx)->state != (unsigned)AEAD_STATE_READY) {
        return AEAD_ERR_STATE;
    }

    st = aead_sha_final_at(AEAD_HMAC_INNER(ctx), inner);
    if (st == AEAD_OK) {
        st = aead_sha_update_at(AEAD_HMAC_OUTER(ctx), inner, sizeof(inner));
    }
    if (st == AEAD_OK) {
        st = aead_sha_final_at(AEAD_HMAC_OUTER(ctx), out);
    }
    aead_secure_zero(inner, sizeof(inner));
    if (st == AEAD_OK) {
        AEAD_HDR_OF(ctx)->state = (uint8_t)AEAD_STATE_FINAL;
    }
    return st;
}

void aead_hmac_sha256_clear(aead_hmac_sha256_ctx *ctx)
{
    if (ctx == NULL) {
        return;
    }
    aead_secure_zero(ctx, sizeof(*ctx));
}

aead_status aead_hmac_sha256(const uint8_t *key, size_t key_len,
                             const uint8_t *data, size_t len,
                             uint8_t out[AEAD_SHA256_DIGEST_BYTES])
{
    aead_hmac_sha256_ctx ctx;
    aead_status st;

    if (out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    st = aead_hmac_sha256_init(&ctx, key, key_len);
    if (st == AEAD_OK) {
        st = aead_hmac_sha256_update(&ctx, data, len);
    }
    if (st == AEAD_OK) {
        st = aead_hmac_sha256_final(&ctx, out);
    }
    aead_hmac_sha256_clear(&ctx);
    return st;
}

aead_status aead_hmac_sha256_verify(const uint8_t *key, size_t key_len,
                                    const uint8_t *data, size_t len,
                                    const uint8_t mac[AEAD_SHA256_DIGEST_BYTES])
{
    uint8_t want[AEAD_SHA256_DIGEST_BYTES];
    aead_status st;

    if (mac == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    st = aead_hmac_sha256(key, key_len, data, len, want);
    if (st == AEAD_OK) {
        st = aead_ct_memcmp(want, mac, sizeof(want)) == 0
                 ? AEAD_OK : AEAD_ERR_AUTH_FAILED;
    }
    aead_secure_zero(want, sizeof(want));
    return st;
}

/* ------------------------------------------------------------------ */
/* HKDF-SHA256 (RFC 5869)                                              */
/* ------------------------------------------------------------------ */

aead_status aead_hkdf_sha256_extract(const uint8_t *salt, size_t salt_len,
                                     const uint8_t *ikm, size_t ikm_len,
                                     uint8_t prk[AEAD_HKDF_SHA256_PRK_BYTES])
{
    static const uint8_t zero_salt[AEAD_HKDF_SHA256_PRK_BYTES] = { 0u };

    if (prk == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if ((salt == NULL && salt_len != 0u) || (ikm == NULL && ikm_len != 0u)) {
        return AEAD_ERR_NULL_PTR;
    }
    if (salt_len == 0u) {
        /* RFC 5869 section 2.2: absent salt means 32 zero bytes. */
        return aead_hmac_sha256(zero_salt, sizeof(zero_salt), ikm, ikm_len,
                                prk);
    }
    return aead_hmac_sha256(salt, salt_len, ikm, ikm_len, prk);
}

aead_status aead_hkdf_sha256_expand(
    const uint8_t prk[AEAD_HKDF_SHA256_PRK_BYTES],
    const uint8_t *info, size_t info_len,
    uint8_t *out, size_t out_len)
{
    aead_hmac_sha256_ctx ctx;
    uint8_t t[AEAD_SHA256_DIGEST_BYTES];
    size_t t_len = 0u;
    size_t done = 0u;
    uint8_t counter = 1u;
    /*
     * Initialised, not just declared: when out_len == 0 the loop body never
     * runs, so st would otherwise be returned uninitialised.  MSVC's C4701
     * caught this (the gcc build did not), and RFC 5869 section 2.3 defines
     * the empty-output case as valid: expand with L = 0 produces no blocks and
     * succeeds.
     */
    aead_status st = AEAD_OK;

    if (prk == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (info == NULL && info_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (out == NULL && out_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (out_len > (size_t)AEAD_HKDF_SHA256_MAX_OUT) {
        return AEAD_ERR_LENGTH_LIMIT;
    }

    while (done < out_len) {
        size_t take;

        st = aead_hmac_sha256_init(&ctx, prk, AEAD_HKDF_SHA256_PRK_BYTES);
        if (st != AEAD_OK) {
            break;
        }
        if (t_len != 0u) {
            st = aead_hmac_sha256_update(&ctx, t, t_len);
        }
        if (st == AEAD_OK && info_len != 0u) {
            st = aead_hmac_sha256_update(&ctx, info, info_len);
        }
        if (st == AEAD_OK) {
            st = aead_hmac_sha256_update(&ctx, &counter, 1u);
        }
        if (st == AEAD_OK) {
            st = aead_hmac_sha256_final(&ctx, t);
        }
        aead_hmac_sha256_clear(&ctx);
        if (st != AEAD_OK) {
            break;
        }
        t_len = AEAD_SHA256_DIGEST_BYTES;

        take = out_len - done;
        if (take > t_len) {
            take = t_len;
        }
        memcpy(out + done, t, take);
        done += take;
        counter++;
    }

    aead_secure_zero(t, sizeof(t));
    return st;
}

aead_status aead_hkdf_sha256(const uint8_t *salt, size_t salt_len,
                             const uint8_t *ikm, size_t ikm_len,
                             const uint8_t *info, size_t info_len,
                             uint8_t *out, size_t out_len)
{
    uint8_t prk[AEAD_HKDF_SHA256_PRK_BYTES];
    aead_status st;

    st = aead_hkdf_sha256_extract(salt, salt_len, ikm, ikm_len, prk);
    if (st == AEAD_OK) {
        st = aead_hkdf_sha256_expand(prk, info, info_len, out, out_len);
    }
    aead_secure_zero(prk, sizeof(prk));
    return st;
}

/* ------------------------------------------------------------------ */
/* Streaming HKDF expand                                              */
/* ------------------------------------------------------------------ */

/*
 * AEAD_HKDF_SHA256_CTX_BYTES (576):
 *   0    16  header
 *   16   32  prk copy
 *   48   32  T(n-1)
 *   80    4  counter of the NEXT block to produce
 *   84    4  bytes already produced
 *   88    4  info length
 *   92    4  bytes of T(n-1) already handed to the caller
 *   96  480  info copy
 *
 * A streaming expand needs the PRK and `info` again for every block, because
 * T(n) = HMAC(prk, T(n-1) || info || n) is not incremental in n.  The context
 * cannot hold a pointer (invariant I2), so both are copied in.
 *
 * WHY THERE IS AN `info` CAP, AND WHY IT IS NOT A DEFECT:
 *
 *   - The one-shot aead_hkdf_sha256_expand() has NO limit on info_len.  It reads
 *     `info` straight from the caller's pointer on each iteration, so it never
 *     needs to store it.
 *   - The streaming form must keep `info` across update() calls.  A public
 *     context may not hold a pointer (invariant I2: a context is memcpy-able and
 *     pointer-free), so `info` has to be COPIED into the context.
 *   - The frozen ABI fixes the context at 576 bytes, which leaves 480 bytes for
 *     that copy.  info_len > 480 therefore returns AEAD_ERR_LENGTH_LIMIT; it is
 *     a capacity consequence of the frozen size, not an implementation bug and
 *     not a silent truncation.
 *   - RFC 5869 places no limit on `info`, but in practice `info` is a protocol
 *     label (e.g. "tls13 hkdf"), far below 480 bytes.  Growing the context to
 *     remove the cap would change a published AEAD_*_BYTES value, which is an
 *     ABI break requiring a fresh cross-audit; that trade was made deliberately.
 *
 *   The HKDF info cap is accepted rather than raised: raising it would be
 *   an ABI break requiring a fresh cross-audit.  The behaviour is
 *   verified by sha256_soft_hkdf_info_cap in tests/soft/test_sha256_soft.c:
 *   info_len == 480 succeeds and matches the one-shot output byte for byte,
 *   info_len == 481 returns AEAD_ERR_LENGTH_LIMIT.
 *
 * `t_used` is what makes ragged update() calls produce the same bytes as the
 * one-shot form: a block that is only partly consumed is finished before the
 * next block is derived.
 */
#define AEAD_HKDF_OFF_PRK   16u
#define AEAD_HKDF_OFF_T     48u
#define AEAD_HKDF_OFF_CTR   80u
#define AEAD_HKDF_OFF_DONE  84u
#define AEAD_HKDF_OFF_INFO_LEN 88u
#define AEAD_HKDF_OFF_T_USED 92u
#define AEAD_HKDF_OFF_INFO  96u

/* Capacity of the in-context `info` copy; 576 - 96.  See the block above. */
#define AEAD_HKDF_INFO_CAP  480u

aead_status aead_hkdf_sha256_expand_init(aead_hkdf_sha256_ctx *ctx,
                                         const uint8_t prk[AEAD_HKDF_SHA256_PRK_BYTES],
                                         const uint8_t *info, size_t info_len)
{
    if (ctx == NULL || prk == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (info == NULL && info_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (info_len > AEAD_HKDF_INFO_CAP) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    memset(ctx, 0, sizeof(*ctx));
    aead_hdr_init(ctx, AEAD_CTX_KIND_HKDF_SHA256, AEAD_CIPHER_NONE,
                  AEAD_BACKEND_SOFT, 0u, 0u, 0u);
    memcpy(ctx->opaque + AEAD_HKDF_OFF_PRK, prk, AEAD_HKDF_SHA256_PRK_BYTES);
    if (info_len != 0u) {
        memcpy(ctx->opaque + AEAD_HKDF_OFF_INFO, info, info_len);
    }
    aead_store_le32(ctx->opaque + AEAD_HKDF_OFF_INFO_LEN, (uint32_t)info_len);
    aead_store_le32(ctx->opaque + AEAD_HKDF_OFF_CTR, 1u);
    aead_store_le32(ctx->opaque + AEAD_HKDF_OFF_DONE, 0u);
    aead_store_le32(ctx->opaque + AEAD_HKDF_OFF_T_USED, 0u);
    return AEAD_OK;
}

aead_status aead_hkdf_sha256_expand_update(aead_hkdf_sha256_ctx *ctx,
                                           uint8_t *out, size_t len)
{
    uint32_t done;
    uint32_t counter;
    uint32_t info_len;
    uint32_t t_used;
    size_t produced = 0u;

    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (out == NULL && len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(ctx, AEAD_CTX_KIND_HKDF_SHA256)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if ((unsigned)AEAD_HDR_OF(ctx)->state != (unsigned)AEAD_STATE_READY) {
        return AEAD_ERR_STATE;
    }

    done = aead_load_le32(ctx->opaque + AEAD_HKDF_OFF_DONE);
    if (len > (size_t)AEAD_HKDF_SHA256_MAX_OUT - (size_t)done) {
        return AEAD_ERR_LENGTH_LIMIT;
    }

    while (produced < len) {
        uint8_t *prev = ctx->opaque + AEAD_HKDF_OFF_T;
        size_t take;
        aead_status st;

        t_used = aead_load_le32(ctx->opaque + AEAD_HKDF_OFF_T_USED);
        if (t_used == 0u) {
            /* Derive the next T(n): HMAC(prk, T(n-1) || info || n). */
            aead_hmac_sha256_ctx hctx;
            uint8_t t[AEAD_SHA256_DIGEST_BYTES];

            counter = aead_load_le32(ctx->opaque + AEAD_HKDF_OFF_CTR);
            info_len = aead_load_le32(ctx->opaque + AEAD_HKDF_OFF_INFO_LEN);

            st = aead_hmac_sha256_init(&hctx,
                                       ctx->opaque + AEAD_HKDF_OFF_PRK,
                                       AEAD_HKDF_SHA256_PRK_BYTES);
            if (st == AEAD_OK && done != 0u) {
                st = aead_hmac_sha256_update(&hctx, prev,
                                             AEAD_SHA256_DIGEST_BYTES);
            }
            if (st == AEAD_OK && info_len != 0u) {
                st = aead_hmac_sha256_update(&hctx,
                                             ctx->opaque + AEAD_HKDF_OFF_INFO,
                                             (size_t)info_len);
            }
            if (st == AEAD_OK) {
                uint8_t c = (uint8_t)(counter & 0xffu);

                st = aead_hmac_sha256_update(&hctx, &c, 1u);
            }
            if (st == AEAD_OK) {
                st = aead_hmac_sha256_final(&hctx, t);
            }
            aead_hmac_sha256_clear(&hctx);
            if (st != AEAD_OK) {
                aead_secure_zero(t, sizeof(t));
                return st;
            }
            memcpy(prev, t, sizeof(t));
            aead_secure_zero(t, sizeof(t));
            aead_store_le32(ctx->opaque + AEAD_HKDF_OFF_CTR, counter + 1u);
            t_used = 0u;
        }

        take = len - produced;
        if (take > (size_t)AEAD_SHA256_DIGEST_BYTES - (size_t)t_used) {
            take = (size_t)AEAD_SHA256_DIGEST_BYTES - (size_t)t_used;
        }
        memcpy(out + produced, prev + t_used, take);
        produced += take;
        done += (uint32_t)take;
        t_used += (uint32_t)take;
        if (t_used == (uint32_t)AEAD_SHA256_DIGEST_BYTES) {
            t_used = 0u;
        }
        aead_store_le32(ctx->opaque + AEAD_HKDF_OFF_DONE, done);
        aead_store_le32(ctx->opaque + AEAD_HKDF_OFF_T_USED, t_used);
    }

    return AEAD_OK;
}

void aead_hkdf_sha256_expand_clear(aead_hkdf_sha256_ctx *ctx)
{
    if (ctx == NULL) {
        return;
    }
    aead_secure_zero(ctx, sizeof(*ctx));
}

/* ------------------------------------------------------------------ */
/* Portable self-test                                                  */
/* ------------------------------------------------------------------ */

/*
 * One FIPS-197 AES-128 block plus the SHA-256 of "abc".  A backend self-test
 * has to be cheap and independent of the KAT files, so the expected values are
 * the published ones from those two standards.
 */
aead_status aead_soft_selftest(void)
{
    static const uint8_t key[16] = {
        0x00u, 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u,
        0x08u, 0x09u, 0x0au, 0x0bu, 0x0cu, 0x0du, 0x0eu, 0x0fu
    };
    static const uint8_t pt[16] = {
        0x00u, 0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u, 0x77u,
        0x88u, 0x99u, 0xaau, 0xbbu, 0xccu, 0xddu, 0xeeu, 0xffu
    };
    static const uint8_t want[16] = {
        0x69u, 0xc4u, 0xe0u, 0xd8u, 0x6au, 0x7bu, 0x04u, 0x30u,
        0xd8u, 0xcdu, 0xb7u, 0x80u, 0x70u, 0xb4u, 0xc5u, 0x5au
    };
    static const uint8_t abc_want[32] = {
        0xbau, 0x78u, 0x16u, 0xbfu, 0x8fu, 0x01u, 0xcfu, 0xeau,
        0x41u, 0x41u, 0x40u, 0xdeu, 0x5du, 0xaeu, 0x22u, 0x23u,
        0xb0u, 0x03u, 0x61u, 0xa3u, 0x96u, 0x17u, 0x7au, 0x9cu,
        0xb4u, 0x10u, 0xffu, 0x61u, 0xf2u, 0x00u, 0x15u, 0xadu
    };
    uint8_t rk[AEAD_AES_RK_BYTES];
    uint8_t out[16];
    uint8_t dig[AEAD_SHA256_DIGEST_BYTES];
    unsigned rounds = 0u;
    unsigned i;
    aead_status st;

    aead_aes_expand_key(rk, key, sizeof(key), &rounds);
    aead_aes_encrypt_block_soft(out, pt, rk, rounds);
    if (aead_ct_memcmp(out, want, sizeof(want)) != 0) {
        aead_secure_zero(rk, sizeof(rk));
        return AEAD_ERR_INTERNAL;
    }
    aead_aes_decrypt_block_soft(out, want, rk, rounds);
    if (aead_ct_memcmp(out, pt, sizeof(pt)) != 0) {
        aead_secure_zero(rk, sizeof(rk));
        return AEAD_ERR_INTERNAL;
    }
    aead_secure_zero(rk, sizeof(rk));

    {
        static const uint8_t abc[3] = { 0x61u, 0x62u, 0x63u };

        st = aead_sha256(abc, sizeof(abc), dig);
    }
    if (st != AEAD_OK) {
        return AEAD_ERR_INTERNAL;
    }
    if (aead_ct_memcmp(dig, abc_want, sizeof(abc_want)) != 0) {
        aead_secure_zero(dig, sizeof(dig));
        return AEAD_ERR_INTERNAL;
    }
    aead_secure_zero(dig, sizeof(dig));

    /* Touch the loop counter so an unused-variable warning cannot appear if the
     * vectors above are ever reduced to one check. */
    i = 0u;
    (void)i;
    return AEAD_OK;
}
