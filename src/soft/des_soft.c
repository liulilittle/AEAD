/*
 * des_soft.c -- portable DES and Triple-DES (FIPS 46-3, SP 800-67).
 *
 * DES is the 64-bit block Feistel cipher with a 56-bit effective key (8 key
 * bytes, one parity bit per byte) and 16 rounds.  Triple-DES is the EDE
 * composition described in SP 800-67: for key material K1 || K2 || K3,
 *
 *     C = E_{K3}( D_{K2}( E_{K1}(P) ) )
 *
 * which is the NIST CAVP and OpenSSL key order (K1 innermost).  EDE2 is the
 * same construction with K3 = K1.  Decryption reverses the composition, so it
 * is the encryption walk with the 16 round subkeys applied in reverse order;
 * no separate inverse S-box or inverse permutation table is needed.
 *
 * SECURITY: 56-bit DES is broken by exhaustive search and two-key 3DES is
 * capped at 112 bits, below current guidance (SP 800-131A restricts 3DES to
 * legacy use).  This file exists only to serve legacy TLS/SSL cipher suites
 * and NIST KAT compliance.  It must not be chosen for new confidential data.
 *
 * TABLE LOOKUPS AND TIMING: the eight S-boxes are indexed by secret data, so
 * this portable path is not constant time against a cache-timing attacker,
 * exactly as the portable AES, SM4 and SEED paths are not.  It contains no
 * secret-dependent branch.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Magic values: "DES ", "DE2 ", "DE3 " in ASCII.  A zeroed or uninitialised
 * context never matches. */
#define AEAD_DES_KEY_MAGIC      0x44455320u
#define AEAD_DES_EDE2_KEY_MAGIC 0x44453220u
#define AEAD_DES_EDE3_KEY_MAGIC 0x44453320u

/* ------------------------------------------------------------------ */
/* Permutation tables (FIPS 46-3)                                      */
/* ------------------------------------------------------------------ */
/*
 * Bit numbering follows FIPS 46-3: bit 1 is the most significant bit of the
 * 64-bit block and bit 64 the least significant.  Every table below is a
 * verbatim transcription; permute() reads them by that convention.
 */

/* PC-1: 64 -> 56.  Drops the eight parity bits. */
static const uint8_t aead_des_pc1[56] = {
    57, 49, 41, 33, 25, 17, 9,
    1, 58, 50, 42, 34, 26, 18,
    10, 2, 59, 51, 43, 35, 27,
    19, 11, 3, 60, 52, 44, 36,
    63, 55, 47, 39, 31, 23, 15,
    7, 62, 54, 46, 38, 30, 22,
    14, 6, 61, 53, 45, 37, 29,
    21, 13, 5, 28, 20, 12, 4
};

/* PC-2: 56 -> 48.  Produces one round subkey. */
static const uint8_t aead_des_pc2[48] = {
    14, 17, 11, 24, 1, 5,
    3, 28, 15, 6, 21, 10,
    23, 19, 12, 4, 26, 8,
    16, 7, 27, 20, 13, 2,
    41, 52, 31, 37, 47, 55,
    30, 40, 51, 45, 33, 48,
    44, 49, 39, 56, 34, 53,
    46, 42, 50, 36, 29, 32
};

/* IP: the initial permutation. */
static const uint8_t aead_des_ip[64] = {
    58, 50, 42, 34, 26, 18, 10, 2,
    60, 52, 44, 36, 28, 20, 12, 4,
    62, 54, 46, 38, 30, 22, 14, 6,
    64, 56, 48, 40, 32, 24, 16, 8,
    57, 49, 41, 33, 25, 17, 9, 1,
    59, 51, 43, 35, 27, 19, 11, 3,
    61, 53, 45, 37, 29, 21, 13, 5,
    63, 55, 47, 39, 31, 23, 15, 7
};

/* FP: the final permutation, which is IP^-1. */
static const uint8_t aead_des_fp[64] = {
    40, 8, 48, 16, 56, 24, 64, 32,
    39, 7, 47, 15, 55, 23, 63, 31,
    38, 6, 46, 14, 54, 22, 62, 30,
    37, 5, 45, 13, 53, 21, 61, 29,
    36, 4, 44, 12, 52, 20, 60, 28,
    35, 3, 43, 11, 51, 19, 59, 27,
    34, 2, 42, 10, 50, 18, 58, 26,
    33, 1, 41, 9, 49, 17, 57, 25
};

/* E: the 32 -> 48 expansion of the round function. */
static const uint8_t aead_des_e[48] = {
    32, 1, 2, 3, 4, 5,
    4, 5, 6, 7, 8, 9,
    8, 9, 10, 11, 12, 13,
    12, 13, 14, 15, 16, 17,
    16, 17, 18, 19, 20, 21,
    20, 21, 22, 23, 24, 25,
    24, 25, 26, 27, 28, 29,
    28, 29, 30, 31, 32, 1
};

/* P: the 32 -> 32 permutation applied to the S-box output. */
static const uint8_t aead_des_p[32] = {
    16, 7, 20, 21, 29, 12, 28, 17,
    1, 15, 23, 26, 5, 18, 31, 10,
    2, 8, 24, 14, 32, 27, 3, 9,
    19, 13, 30, 6, 22, 11, 4, 25
};

/* Rotation schedule: one entry per round (FIPS 46-3 key schedule). */
static const uint8_t aead_des_shifts[16] = {
    1, 1, 2, 2, 2, 2, 2, 2, 1, 2, 2, 2, 2, 2, 2, 1
};

/*
 * S-boxes S1..S8, each 4 rows x 16 columns, flattened row-major.  Row index is
 * (outer bits b1 b6), column index is (inner bits b2..b5); the FIPS 46-3
 * tables are printed with that layout, so the transcription below is direct.
 */
static const uint8_t aead_des_sbox[8][64] = {
    {   /* S1 */
        14, 4, 13, 1, 2, 15, 11, 8, 3, 10, 6, 12, 5, 9, 0, 7,
        0, 15, 7, 4, 14, 2, 13, 1, 10, 6, 12, 11, 9, 5, 3, 8,
        4, 1, 14, 8, 13, 6, 2, 11, 15, 12, 9, 7, 3, 10, 5, 0,
        15, 12, 8, 2, 4, 9, 1, 7, 5, 11, 3, 14, 10, 0, 6, 13
    },
    {   /* S2 */
        15, 1, 8, 14, 6, 11, 3, 4, 9, 7, 2, 13, 12, 0, 5, 10,
        3, 13, 4, 7, 15, 2, 8, 14, 12, 0, 1, 10, 6, 9, 11, 5,
        0, 14, 7, 11, 10, 4, 13, 1, 5, 8, 12, 6, 9, 3, 2, 15,
        13, 8, 10, 1, 3, 15, 4, 2, 11, 6, 7, 12, 0, 5, 14, 9
    },
    {   /* S3 */
        10, 0, 9, 14, 6, 3, 15, 5, 1, 13, 12, 7, 11, 4, 2, 8,
        13, 7, 0, 9, 3, 4, 6, 10, 2, 8, 5, 14, 12, 11, 15, 1,
        13, 6, 4, 9, 8, 15, 3, 0, 11, 1, 2, 12, 5, 10, 14, 7,
        1, 10, 13, 0, 6, 9, 8, 7, 4, 15, 14, 3, 11, 5, 2, 12
    },
    {   /* S4 */
        7, 13, 14, 3, 0, 6, 9, 10, 1, 2, 8, 5, 11, 12, 4, 15,
        13, 8, 11, 5, 6, 15, 0, 3, 4, 7, 2, 12, 1, 10, 14, 9,
        10, 6, 9, 0, 12, 11, 7, 13, 15, 1, 3, 14, 5, 2, 8, 4,
        3, 15, 0, 6, 10, 1, 13, 8, 9, 4, 5, 11, 12, 7, 2, 14
    },
    {   /* S5 */
        2, 12, 4, 1, 7, 10, 11, 6, 8, 5, 3, 15, 13, 0, 14, 9,
        14, 11, 2, 12, 4, 7, 13, 1, 5, 0, 15, 10, 3, 9, 8, 6,
        4, 2, 1, 11, 10, 13, 7, 8, 15, 9, 12, 5, 6, 3, 0, 14,
        11, 8, 12, 7, 1, 14, 2, 13, 6, 15, 0, 9, 10, 4, 5, 3
    },
    {   /* S6 */
        12, 1, 10, 15, 9, 2, 6, 8, 0, 13, 3, 4, 14, 7, 5, 11,
        10, 15, 4, 2, 7, 12, 9, 5, 6, 1, 13, 14, 0, 11, 3, 8,
        9, 14, 15, 5, 2, 8, 12, 3, 7, 0, 4, 10, 1, 13, 11, 6,
        4, 3, 2, 12, 9, 5, 15, 10, 11, 14, 1, 7, 6, 0, 8, 13
    },
    {   /* S7 */
        4, 11, 2, 14, 15, 0, 8, 13, 3, 12, 9, 7, 5, 10, 6, 1,
        13, 0, 11, 7, 4, 9, 1, 10, 14, 3, 5, 12, 2, 15, 8, 6,
        1, 4, 11, 13, 12, 3, 7, 14, 10, 15, 6, 8, 0, 5, 9, 2,
        6, 11, 13, 8, 1, 4, 10, 7, 9, 5, 0, 15, 14, 2, 3, 12
    },
    {   /* S8 */
        13, 2, 8, 4, 6, 15, 11, 1, 10, 9, 3, 14, 5, 0, 12, 7,
        1, 15, 13, 8, 10, 3, 7, 4, 12, 5, 6, 11, 0, 14, 9, 2,
        7, 11, 4, 1, 9, 12, 14, 2, 0, 6, 10, 13, 15, 3, 5, 8,
        2, 1, 14, 7, 4, 10, 8, 13, 15, 12, 9, 0, 3, 5, 6, 11
    }
};

/* ------------------------------------------------------------------ */
/* Bit-level helpers                                                   */
/* ------------------------------------------------------------------ */

/*
 * Apply a FIPS-numbered permutation.  `tbl[i]` is a 1-based bit position in an
 * `inbits`-wide value (bit 1 = MSB); the result has `nbits` bits, with the
 * first table entry landing in the most significant position.
 */
static uint64_t aead_des_permute(uint64_t in, const uint8_t *tbl,
                                 unsigned nbits, unsigned inbits)
{
    uint64_t out = 0u;
    unsigned i;

    for (i = 0u; i < nbits; i++) {
        unsigned shift = inbits - (unsigned)tbl[i];

        out = (out << 1) | ((in >> shift) & 1u);
    }
    return out;
}

static uint64_t aead_des_load_be64(const uint8_t in[8])
{
    return aead_load_be64(in);
}

static void aead_des_store_be64(uint8_t out[8], uint64_t v)
{
    aead_store_be64(out, v);
}

/* The two permutations the test checks directly against FIPS 46-3: they must
 * be exact inverses of each other on all 64-bit inputs. */
uint64_t aead_des_ip_soft(uint64_t block)
{
    return aead_des_permute(block, aead_des_ip, 64u, 64u);
}

uint64_t aead_des_fp_soft(uint64_t block)
{
    return aead_des_permute(block, aead_des_fp, 64u, 64u);
}

/* ------------------------------------------------------------------ */
/* Key schedule                                                        */
/* ------------------------------------------------------------------ */

void aead_des_expand_key_soft(uint64_t rk[AEAD_DES_RK_WORDS],
                              const uint8_t key[AEAD_DES_KEY_SIZE])
{
    uint64_t k = aead_des_load_be64(key);
    uint64_t cd = aead_des_permute(k, aead_des_pc1, 56u, 64u);
    uint32_t c = (uint32_t)((cd >> 28) & 0x0fffffffu);
    uint32_t d = (uint32_t)(cd & 0x0fffffffu);
    unsigned i;

    for (i = 0u; i < AEAD_DES_ROUNDS; i++) {
        unsigned s = (unsigned)aead_des_shifts[i];

        c = ((c << s) | (c >> (28u - s))) & 0x0fffffffu;
        d = ((d << s) | (d >> (28u - s))) & 0x0fffffffu;
        rk[i] = aead_des_permute(((uint64_t)c << 28) | (uint64_t)d,
                                 aead_des_pc2, 48u, 56u);
    }
    aead_secure_zero(&k, sizeof(k));
    aead_secure_zero(&cd, sizeof(cd));
    aead_secure_zero(&c, sizeof(c));
    aead_secure_zero(&d, sizeof(d));
}

/* ------------------------------------------------------------------ */
/* Round function and block core                                       */
/* ------------------------------------------------------------------ */

/* f(R, K) = P(S(E(R) xor K)). */
static uint32_t aead_des_f(uint32_t r, uint64_t subkey)
{
    uint64_t x = aead_des_permute((uint64_t)r, aead_des_e, 48u, 32u) ^ subkey;
    uint32_t s = 0u;
    unsigned i;

    for (i = 0u; i < 8u; i++) {
        /* Six-bit group i, most significant group first. */
        unsigned shift = 42u - 6u * i;
        uint32_t group = (uint32_t)((x >> shift) & 0x3fu);
        uint32_t row = ((group >> 4) & 0x2u) | (group & 0x1u);
        uint32_t col = (group >> 1) & 0xfu;
        uint32_t v = (uint32_t)aead_des_sbox[i][row * 16u + col];

        s = (s << 4) | v;
    }
    return (uint32_t)aead_des_permute((uint64_t)s, aead_des_p, 32u, 32u);
}

/*
 * One DES block.  `decrypt != 0` walks the subkeys backwards, which is the
 * only difference between the two directions (FIPS 46-3 section 4).
 */
static uint64_t aead_des_crypt(uint64_t block, const uint64_t rk[16], int decrypt)
{
    uint64_t perm = aead_des_permute(block, aead_des_ip, 64u, 64u);
    uint32_t l = (uint32_t)(perm >> 32);
    uint32_t r = (uint32_t)(perm & 0xffffffffu);
    unsigned i;

    for (i = 0u; i < AEAD_DES_ROUNDS; i++) {
        unsigned j = (decrypt != 0) ? (AEAD_DES_ROUNDS - 1u - i) : i;
        uint32_t t = l ^ aead_des_f(r, rk[j]);

        l = r;
        r = t;
    }
    /* The 16th round leaves the halves unswapped, so the preoutput is R||L. */
    return aead_des_permute(((uint64_t)r << 32) | (uint64_t)l,
                            aead_des_fp, 64u, 64u);
}

/* ------------------------------------------------------------------ */
/* Context validation and single-block entry points                    */
/* ------------------------------------------------------------------ */

static int aead_des_ctx_ok(const aead_des_key *ctx)
{
    return ctx != NULL && ctx->magic == AEAD_DES_KEY_MAGIC;
}

static int aead_des_ede2_ctx_ok(const aead_des_ede2_key *ctx)
{
    return ctx != NULL && ctx->magic == AEAD_DES_EDE2_KEY_MAGIC;
}

static int aead_des_ede3_ctx_ok(const aead_des_ede3_key *ctx)
{
    return ctx != NULL && ctx->magic == AEAD_DES_EDE3_KEY_MAGIC;
}

aead_status aead_des_init(aead_des_key *ctx, const uint8_t *key,
                          size_t key_len)
{
    if (ctx == NULL || key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (key_len != (size_t)AEAD_DES_KEY_SIZE) {
        aead_secure_zero(ctx, sizeof(*ctx));
        return AEAD_ERR_KEY_LEN;
    }
    aead_des_expand_key_soft(ctx->rk, key);
    ctx->reserved = 0u;
    ctx->magic = AEAD_DES_KEY_MAGIC;
    return AEAD_OK;
}

aead_status aead_des_ede2_init(aead_des_ede2_key *ctx, const uint8_t *key,
                               size_t key_len)
{
    if (ctx == NULL || key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (key_len != (size_t)AEAD_DES_EDE2_KEY_SIZE) {
        aead_secure_zero(ctx, sizeof(*ctx));
        return AEAD_ERR_KEY_LEN;
    }
    aead_des_expand_key_soft(ctx->rk1, key);
    aead_des_expand_key_soft(ctx->rk2, key + AEAD_DES_KEY_SIZE);
    ctx->reserved = 0u;
    ctx->magic = AEAD_DES_EDE2_KEY_MAGIC;
    return AEAD_OK;
}

aead_status aead_des_ede3_init(aead_des_ede3_key *ctx, const uint8_t *key,
                               size_t key_len)
{
    if (ctx == NULL || key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (key_len != (size_t)AEAD_DES_EDE3_KEY_SIZE) {
        aead_secure_zero(ctx, sizeof(*ctx));
        return AEAD_ERR_KEY_LEN;
    }
    aead_des_expand_key_soft(ctx->rk1, key);
    aead_des_expand_key_soft(ctx->rk2, key + AEAD_DES_KEY_SIZE);
    aead_des_expand_key_soft(ctx->rk3, key + 2u * AEAD_DES_KEY_SIZE);
    ctx->reserved = 0u;
    ctx->magic = AEAD_DES_EDE3_KEY_MAGIC;
    return AEAD_OK;
}

void aead_des_clear(aead_des_key *ctx)
{
    if (ctx != NULL) {
        aead_secure_zero(ctx, sizeof(*ctx));
    }
}

void aead_des_ede2_clear(aead_des_ede2_key *ctx)
{
    if (ctx != NULL) {
        aead_secure_zero(ctx, sizeof(*ctx));
    }
}

void aead_des_ede3_clear(aead_des_ede3_key *ctx)
{
    if (ctx != NULL) {
        aead_secure_zero(ctx, sizeof(*ctx));
    }
}

/*
 * Shared argument checks for one 8-byte block.  A NULL pointer in any
 * parameter position is AEAD_ERR_NULL_PTR; a non-NULL but uninitialised or
 * cleared context is AEAD_ERR_CTX_CORRUPT.  `in == out` is allowed; any other
 * overlap is rejected.
 */
static aead_status aead_des_block_check(const void *ctx, int ctx_ok,
                                        const uint8_t *in, const uint8_t *out)
{
    if (ctx == NULL || in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!ctx_ok) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (in != out && aead_ranges_overlap(in, AEAD_DES_BLOCK_SIZE, out,
                                        AEAD_DES_BLOCK_SIZE) != 0) {
        return AEAD_ERR_OVERLAP;
    }
    return AEAD_OK;
}

static aead_status aead_des_one(const aead_des_key *ctx, int decrypt,
                                const uint8_t *in, uint8_t *out)
{
    uint8_t tmp[AEAD_DES_BLOCK_SIZE];
    aead_status st;

    st = aead_des_block_check(ctx, aead_des_ctx_ok(ctx), in, out);
    if (st != AEAD_OK) {
        return st;
    }
    aead_des_store_be64(tmp, aead_des_crypt(aead_des_load_be64(in), ctx->rk,
                                            decrypt));
    memcpy(out, tmp, sizeof(tmp));
    aead_secure_zero(tmp, sizeof(tmp));
    return AEAD_OK;
}

/*
 * EDE3 on one 64-bit block.  Encryption is E_{K3}(D_{K2}(E_{K1}(x))), applied
 * innermost first; decryption applies the exact inverse composition, which is
 * the encryption walk with the key order and the direction of each DES call
 * reversed.
 */
static uint64_t aead_des_ede3_core(uint64_t b, const uint64_t rk1[16],
                                   const uint64_t rk2[16],
                                   const uint64_t rk3[16], int decrypt)
{
    if (decrypt != 0) {
        b = aead_des_crypt(b, rk3, 1);
        b = aead_des_crypt(b, rk2, 0);
        b = aead_des_crypt(b, rk1, 1);
    } else {
        b = aead_des_crypt(b, rk1, 0);
        b = aead_des_crypt(b, rk2, 1);
        b = aead_des_crypt(b, rk3, 0);
    }
    return b;
}

static aead_status aead_des_ede2_one(const aead_des_ede2_key *ctx, int decrypt,
                                     const uint8_t *in, uint8_t *out)
{
    uint8_t tmp[AEAD_DES_BLOCK_SIZE];
    uint64_t b;
    aead_status st;

    st = aead_des_block_check(ctx, aead_des_ede2_ctx_ok(ctx), in, out);
    if (st != AEAD_OK) {
        return st;
    }
    /* EDE2 is EDE3 with K3 = K1. */
    b = aead_des_ede3_core(aead_des_load_be64(in), ctx->rk1, ctx->rk2,
                           ctx->rk1, decrypt);
    aead_des_store_be64(tmp, b);
    memcpy(out, tmp, sizeof(tmp));
    aead_secure_zero(tmp, sizeof(tmp));
    aead_secure_zero(&b, sizeof(b));
    return AEAD_OK;
}

static aead_status aead_des_ede3_one(const aead_des_ede3_key *ctx, int decrypt,
                                     const uint8_t *in, uint8_t *out)
{
    uint8_t tmp[AEAD_DES_BLOCK_SIZE];
    uint64_t b;
    aead_status st;

    st = aead_des_block_check(ctx, aead_des_ede3_ctx_ok(ctx), in, out);
    if (st != AEAD_OK) {
        return st;
    }
    b = aead_des_ede3_core(aead_des_load_be64(in), ctx->rk1, ctx->rk2, ctx->rk3,
                           decrypt);
    aead_des_store_be64(tmp, b);
    memcpy(out, tmp, sizeof(tmp));
    aead_secure_zero(tmp, sizeof(tmp));
    aead_secure_zero(&b, sizeof(b));
    return AEAD_OK;
}

aead_status aead_des_encrypt_block(const aead_des_key *ctx, const uint8_t *in,
                                   uint8_t *out)
{
    return aead_des_one(ctx, 0, in, out);
}

aead_status aead_des_decrypt_block(const aead_des_key *ctx, const uint8_t *in,
                                   uint8_t *out)
{
    return aead_des_one(ctx, 1, in, out);
}

aead_status aead_des_ede2_encrypt_block(const aead_des_ede2_key *ctx,
                                        const uint8_t *in, uint8_t *out)
{
    return aead_des_ede2_one(ctx, 0, in, out);
}

aead_status aead_des_ede2_decrypt_block(const aead_des_ede2_key *ctx,
                                        const uint8_t *in, uint8_t *out)
{
    return aead_des_ede2_one(ctx, 1, in, out);
}

aead_status aead_des_ede3_encrypt_block(const aead_des_ede3_key *ctx,
                                        const uint8_t *in, uint8_t *out)
{
    return aead_des_ede3_one(ctx, 0, in, out);
}

aead_status aead_des_ede3_decrypt_block(const aead_des_ede3_key *ctx,
                                        const uint8_t *in, uint8_t *out)
{
    return aead_des_ede3_one(ctx, 1, in, out);
}

/* ------------------------------------------------------------------ */
/* Bulk blocks (EDE3)                                                  */
/* ------------------------------------------------------------------ */

static aead_status aead_des_ede3_many(const aead_des_ede3_key *ctx,
                                      int decrypt, const uint8_t *in,
                                      uint8_t *out, size_t nblocks)
{
    size_t i;

    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_des_ede3_ctx_ok(ctx)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (nblocks == 0u) {
        /* A successful no-op (aead_des.h), but the context is still checked
         * above so a cleared context is reported. */
        return AEAD_OK;
    }
    if (in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (nblocks > ((size_t)-1) / (size_t)AEAD_DES_BLOCK_SIZE) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (in != out && aead_ranges_overlap(in, nblocks * (size_t)AEAD_DES_BLOCK_SIZE,
                                        out,
                                        nblocks * (size_t)AEAD_DES_BLOCK_SIZE) != 0) {
        return AEAD_ERR_OVERLAP;
    }
#if defined(AEAD_ARCH_X86_64) || defined(AEAD_ARCH_ARM64)
    /*
     * Accelerated path: the latched backend's DES-EDE3 kernel, when the CPU
     * can run it and the call has at least one whole 128-block group.  The
     * kernel consumes only whole groups and returns how many it took, so the
     * loop below finishes the remainder with the portable kernel.  DES carries
     * its own key context rather than an aead_key, so there is no backend in
     * the header to latch; the backend is resolved from the CPU each call (the
     * table is read-only after init, so this is a load and an indirect call).
     */
    {
        aead_backend be = aead_backend_best();
        aead_backend forced = aead_backend_forced();
        const aead_backend_ops *ops;

        /* Honour an explicit force (the test hook or aead_backend_force()):
         * a forced SOFT request must really use the portable table, whose DES
         * slots are NULL.  Without this, aead_backend_best() would still name
         * the CPU-best backend and the force would be silently ignored. */
        if (forced != AEAD_BACKEND_AUTO) {
            be = forced;
        }
        ops = aead_ops_for(be);
        if (nblocks >= 128u && ops->des_ede3_blocks != NULL) {
            size_t done = ops->des_ede3_blocks(out, in, nblocks,
                                               ctx->rk1, ctx->rk2, ctx->rk3,
                                               decrypt);
            in += done * (size_t)AEAD_DES_BLOCK_SIZE;
            out += done * (size_t)AEAD_DES_BLOCK_SIZE;
            nblocks -= done;
        }
    }
#endif
    for (i = 0u; i < nblocks; i++) {
        uint8_t tmp[AEAD_DES_BLOCK_SIZE];
        size_t off = i * (size_t)AEAD_DES_BLOCK_SIZE;

        /* One implementation of the EDE3 composition for both the single-block
         * and the bulk form: a duplicated key order here is exactly the kind of
         * divergence that makes bulk output disagree with block output. */
        aead_des_store_be64(tmp, aead_des_ede3_core(
            aead_des_load_be64(in + off), ctx->rk1, ctx->rk2, ctx->rk3,
            decrypt));
        memcpy(out + off, tmp, sizeof(tmp));
        aead_secure_zero(tmp, sizeof(tmp));
    }
    return AEAD_OK;
}

aead_status aead_des_ede3_encrypt_blocks(const aead_des_ede3_key *ctx,
                                         const uint8_t *in, uint8_t *out,
                                         size_t nblocks)
{
    return aead_des_ede3_many(ctx, 0, in, out, nblocks);
}

aead_status aead_des_ede3_decrypt_blocks(const aead_des_ede3_key *ctx,
                                         const uint8_t *in, uint8_t *out,
                                         size_t nblocks)
{
    return aead_des_ede3_many(ctx, 1, in, out, nblocks);
}

/* ------------------------------------------------------------------ */
/* ECB over len bytes                                                  */
/* ------------------------------------------------------------------ */

static aead_status aead_des_ede3_ecb(const aead_des_ede3_key *ctx, int decrypt,
                                     const uint8_t *in, size_t len, uint8_t *out,
                                     size_t out_cap)
{
    if (len == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if ((len % (size_t)AEAD_DES_BLOCK_SIZE) != 0u) {
        return AEAD_ERR_INCOMPLETE_BLOCK;
    }
    if (out_cap < len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    return aead_des_ede3_many(ctx, decrypt, in, out,
                              len / (size_t)AEAD_DES_BLOCK_SIZE);
}

aead_status aead_des_ede3_ecb_encrypt(const aead_des_ede3_key *ctx,
                                      const uint8_t *in, size_t len, uint8_t *out,
                                      size_t out_cap)
{
    return aead_des_ede3_ecb(ctx, 0, in, len, out, out_cap);
}

aead_status aead_des_ede3_ecb_decrypt(const aead_des_ede3_key *ctx,
                                      const uint8_t *in, size_t len, uint8_t *out,
                                      size_t out_cap)
{
    return aead_des_ede3_ecb(ctx, 1, in, len, out, out_cap);
}
