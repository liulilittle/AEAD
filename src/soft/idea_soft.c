/*
 * idea_soft.c -- portable IDEA, 64-bit block, 128-bit key.
 *
 * IDEA is the Lai-Massey cipher of Lai and Massey (1991).  RFC 3058 only
 * profiles IDEA for CMS/S-MIME; it does not define the primitive.  The
 * definition used here is the one reproduced by ISO/IEC 18033-3 and the ETH
 * reference implementation:
 *
 *   - 52 16-bit subkeys: take eight words from the 128-bit key, rotate the
 *     key left 25 bits, repeat; the last group contributes only four keys;
 *   - eight rounds, each with two multiplications modulo 65537, two
 *     additions modulo 65536, a four-word XOR network and two more
 *     multiplications/additions with the MA keys;
 *   - a final output transformation (mul, add, add, mul).
 *
 * GF(2^16+1) ARITHMETIC: multiplication is modulo 65537, with the 16-bit
 * word 0 standing for 65536.  The neutral element maps back to 0 in the
 * output representation when the product is exactly 65536.  The modular
 * inverse used by the decryption schedule is computed as x^65535 mod 65537
 * (Fermat; 65537 is prime), which gives inv(0) = 0 because 0 represents
 * -1, whose inverse is itself.  The unit test checks mul(x, inv(x)) == 1
 * for every x in 1..65535.
 *
 * DECRYPTION SCHEDULE: U1 = K49^-1, U2 = -K50, U3 = -K51, U4 = K52^-1,
 * U5 = K47, U6 = K48; for each subsequent reverse round the four input keys
 * are inverted/negated with the two middle addition keys crossed (because
 * the round swaps them), and the MA keys come from the round being undone;
 * the final four keys are K1^-1, -K2, -K3, K4^-1.  The schedule is derived
 * once at init.
 *
 * SECURITY: IDEA is obsolete and only present for the legacy TLS suite
 * TLS_RSA_WITH_IDEA_CBC_SHA (0x0007) and KAT compliance.  The block
 * function has no table lookup and no secret-dependent branch; the key
 * schedule's inverse runs once over key material.  This is the portable
 * correctness fallback, not a claim of constant-time machine code.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_soft_internal.h"

#include <aead/aead_idea.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

AEAD_STATIC_ASSERT(sizeof(aead_idea_key) == AEAD_IDEA_KEY_BYTES,
                   idea_key_bytes);
AEAD_STATIC_ASSERT(AEAD_IDEA_SUBKEYS == 52u, idea_subkeys);

/* 65537 = 2^16 + 1, the IDEA multiplicative group modulus. */
#define AEAD_IDEA_MOD 65537u

/* ------------------------------------------------------------------ */
/* GF(2^16+1) arithmetic                                               */
/* ------------------------------------------------------------------ */

/*
 * Multiply modulo 65537.  A zero input word denotes 65536; a zero result
 * word denotes 65536 as well (this only happens for 0 * 0 = 65536).
 */
uint16_t aead_idea_mul_soft(uint16_t a, uint16_t b)
{
    uint32_t x = (a == 0u) ? 65536u : (uint32_t)a;
    uint32_t y = (b == 0u) ? 65536u : (uint32_t)b;
    uint32_t r = (uint32_t)(((uint64_t)x * (uint64_t)y) % AEAD_IDEA_MOD);

    return (uint16_t)(r & 0xFFFFu);
}

/* base^exp mod 65537, used only for the multiplicative inverse. */
static uint16_t aead_idea_pow(uint32_t base, uint32_t exp)
{
    uint32_t result = 1u;
    uint32_t b = base % AEAD_IDEA_MOD;

    while (exp != 0u) {
        if ((exp & 1u) != 0u) {
            result = (uint32_t)(((uint64_t)result * (uint64_t)b)
                                % AEAD_IDEA_MOD);
        }
        b = (uint32_t)(((uint64_t)b * (uint64_t)b) % AEAD_IDEA_MOD);
        exp >>= 1;
    }
    return (uint16_t)(result & 0xFFFFu);
}

/* Multiplicative inverse modulo 65537; inv(0) == 0 (the -1 representation). */
uint16_t aead_idea_inv_soft(uint16_t a)
{
    uint32_t x = (a == 0u) ? 65536u : (uint32_t)a;

    /* 65537 is prime, so x^(65535) == x^-1 (Fermat's little theorem). */
    return aead_idea_pow(x, 65535u);
}

/* ------------------------------------------------------------------ */
/* Key schedule                                                        */
/* ------------------------------------------------------------------ */

/*
 * Rotate the 128-bit key buffer left by 25 bits.  Big-endian byte order:
 * 25 bits is three whole bytes plus one bit.
 */
static void aead_idea_rotl25(uint8_t k[16])
{
    uint8_t t[16];
    uint8_t carry;
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        t[i] = k[(i + 3u) % 16u];
    }
    carry = (uint8_t)(t[0] >> 7);
    for (i = 0u; i < 15u; i++) {
        k[i] = (uint8_t)((t[i] << 1) | (t[i + 1u] >> 7));
    }
    k[15] = (uint8_t)((t[15] << 1) | carry);
    aead_secure_zero(t, sizeof(t));
}

/*
 * Derive the 52 decryption subkeys from the encryption schedule.  The
 * middle addition keys are crossed for every reverse round that uses the
 * swap (rounds 2..8 in decryption order); the first reverse round and the
 * final output inverse keep their natural order.  See the file header.
 */
static void aead_idea_derive_dec(aead_idea_key *ctx)
{
    unsigned i;

    ctx->dk[0] = aead_idea_inv_soft(ctx->ek[48]);
    ctx->dk[1] = (uint16_t)(0u - (unsigned)ctx->ek[49]);
    ctx->dk[2] = (uint16_t)(0u - (unsigned)ctx->ek[50]);
    ctx->dk[3] = aead_idea_inv_soft(ctx->ek[51]);
    ctx->dk[4] = ctx->ek[46];
    ctx->dk[5] = ctx->ek[47];

    for (i = 1u; i <= 7u; i++) {
        unsigned b = 6u * (8u - i);
        unsigned o = 6u * i;

        ctx->dk[o] = aead_idea_inv_soft(ctx->ek[b]);
        /* Crossed: dk gets -K(b+3), -K(b+2) in the two addition slots. */
        ctx->dk[o + 1u] = (uint16_t)(0u - (unsigned)ctx->ek[b + 2u]);
        ctx->dk[o + 2u] = (uint16_t)(0u - (unsigned)ctx->ek[b + 1u]);
        ctx->dk[o + 3u] = aead_idea_inv_soft(ctx->ek[b + 3u]);
        ctx->dk[o + 4u] = ctx->ek[6u * (7u - i) + 4u];
        ctx->dk[o + 5u] = ctx->ek[6u * (7u - i) + 5u];
    }

    ctx->dk[48] = aead_idea_inv_soft(ctx->ek[0]);
    ctx->dk[49] = (uint16_t)(0u - (unsigned)ctx->ek[1]);
    ctx->dk[50] = (uint16_t)(0u - (unsigned)ctx->ek[2]);
    ctx->dk[51] = aead_idea_inv_soft(ctx->ek[3]);
}

static void aead_idea_expand(aead_idea_key *ctx, const uint8_t key[16])
{
    uint8_t k[16];
    unsigned i;

    memcpy(k, key, sizeof(k));
    for (i = 0u; i < AEAD_IDEA_SUBKEYS; i++) {
        unsigned w = (2u * i) % 16u;

        ctx->ek[i] = (uint16_t)((uint16_t)((uint16_t)k[w] << 8) |
                                (uint16_t)k[w + 1u]);
        if ((i & 7u) == 7u && (i + 1u) < AEAD_IDEA_SUBKEYS) {
            aead_idea_rotl25(k);
        }
    }
    aead_secure_zero(k, sizeof(k));
    aead_idea_derive_dec(ctx);
}

/* ------------------------------------------------------------------ */
/* Block cipher                                                        */
/* ------------------------------------------------------------------ */

/* One IDEA round: the six keys are k[0]..k[5]. */
static void aead_idea_round(uint16_t x[4], const uint16_t k[6])
{
    uint16_t a = aead_idea_mul_soft(x[0], k[0]);
    uint16_t b = (uint16_t)(x[1] + k[1]);
    uint16_t c = (uint16_t)(x[2] + k[2]);
    uint16_t d = aead_idea_mul_soft(x[3], k[3]);
    uint16_t t0 = aead_idea_mul_soft((uint16_t)(a ^ c), k[4]);
    uint16_t t1 = aead_idea_mul_soft((uint16_t)((uint16_t)(b ^ d) + t0),
                                     k[5]);
    uint16_t t2 = (uint16_t)(t0 + t1);

    x[0] = (uint16_t)(a ^ t1);
    x[1] = (uint16_t)(c ^ t1);
    x[2] = (uint16_t)(b ^ t2);
    x[3] = (uint16_t)(d ^ t2);
}

static void aead_idea_crypt(const aead_idea_key *ctx, int decrypt,
                            const uint8_t in[AEAD_IDEA_BLOCK_SIZE],
                            uint8_t out[AEAD_IDEA_BLOCK_SIZE])
{
    const uint16_t *k = (decrypt != 0) ? ctx->dk : ctx->ek;
    uint16_t x[4];
    uint16_t y0;
    uint16_t y1;
    uint16_t y2;
    uint16_t y3;
    unsigned r;

    x[0] = (uint16_t)((uint16_t)((uint16_t)in[0] << 8) | (uint16_t)in[1]);
    x[1] = (uint16_t)((uint16_t)((uint16_t)in[2] << 8) | (uint16_t)in[3]);
    x[2] = (uint16_t)((uint16_t)((uint16_t)in[4] << 8) | (uint16_t)in[5]);
    x[3] = (uint16_t)((uint16_t)((uint16_t)in[6] << 8) | (uint16_t)in[7]);

    for (r = 0u; r < AEAD_IDEA_ROUNDS; r++) {
        aead_idea_round(x, k + 6u * r);
    }

    /* Output transformation; the round already swapped the middle words. */
    y0 = aead_idea_mul_soft(x[0], k[48]);
    y1 = (uint16_t)(x[2] + k[49]);
    y2 = (uint16_t)(x[1] + k[50]);
    y3 = aead_idea_mul_soft(x[3], k[51]);

    out[0] = (uint8_t)(y0 >> 8);
    out[1] = (uint8_t)(y0 & 0xFFu);
    out[2] = (uint8_t)(y1 >> 8);
    out[3] = (uint8_t)(y1 & 0xFFu);
    out[4] = (uint8_t)(y2 >> 8);
    out[5] = (uint8_t)(y2 & 0xFFu);
    out[6] = (uint8_t)(y3 >> 8);
    out[7] = (uint8_t)(y3 & 0xFFu);
    aead_secure_zero(x, sizeof(x));
    aead_secure_zero(&y0, sizeof(y0));
    aead_secure_zero(&y1, sizeof(y1));
    aead_secure_zero(&y2, sizeof(y2));
    aead_secure_zero(&y3, sizeof(y3));
}

/* ------------------------------------------------------------------ */
/* Public entry points                                                 */
/* ------------------------------------------------------------------ */

aead_status aead_idea_init(aead_idea_key *ctx, const uint8_t *key,
                           size_t key_len)
{
    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    memset(ctx, 0, sizeof(*ctx));
    if (key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (key_len != (size_t)AEAD_IDEA_KEY_SIZE) {
        return AEAD_ERR_KEY_LEN;
    }

    aead_idea_expand(ctx, key);
    ctx->rounds = (uint8_t)AEAD_IDEA_ROUNDS;
    ctx->key_len = (uint8_t)AEAD_IDEA_KEY_SIZE;
    ctx->magic = AEAD_IDEA_KEY_MAGIC;
    return AEAD_OK;
}

void aead_idea_clear(aead_idea_key *ctx)
{
    if (ctx != NULL) {
        aead_secure_zero(ctx, sizeof(*ctx));
    }
}

static int aead_idea_ctx_ok(const aead_idea_key *ctx)
{
    return ctx->magic == AEAD_IDEA_KEY_MAGIC &&
           ctx->rounds == (uint8_t)AEAD_IDEA_ROUNDS &&
           ctx->key_len == (uint8_t)AEAD_IDEA_KEY_SIZE;
}

static aead_status aead_idea_block_check(const aead_idea_key *ctx,
                                         const uint8_t *in, const uint8_t *out)
{
    if (ctx == NULL || in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_idea_ctx_ok(ctx)) {
        return AEAD_ERR_STATE;
    }
    if (in != out && aead_ranges_overlap(in, AEAD_IDEA_BLOCK_SIZE, out,
                                         AEAD_IDEA_BLOCK_SIZE) != 0) {
        return AEAD_ERR_OVERLAP;
    }
    return AEAD_OK;
}

static aead_status aead_idea_one(const aead_idea_key *ctx, int decrypt,
                                 const uint8_t *in, uint8_t *out)
{
    uint8_t tmp[AEAD_IDEA_BLOCK_SIZE];
    aead_status st;

    st = aead_idea_block_check(ctx, in, out);
    if (st != AEAD_OK) {
        return st;
    }
    aead_idea_crypt(ctx, decrypt, in, tmp);
    memcpy(out, tmp, sizeof(tmp));
    aead_secure_zero(tmp, sizeof(tmp));
    return AEAD_OK;
}

aead_status aead_idea_encrypt_block(const aead_idea_key *ctx,
                                    const uint8_t *in, uint8_t *out)
{
    return aead_idea_one(ctx, 0, in, out);
}

aead_status aead_idea_decrypt_block(const aead_idea_key *ctx,
                                    const uint8_t *in, uint8_t *out)
{
    return aead_idea_one(ctx, 1, in, out);
}

static aead_status aead_idea_many(const aead_idea_key *ctx, int decrypt,
                                  const uint8_t *in, uint8_t *out,
                                  size_t nblocks)
{
    size_t i;

    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_idea_ctx_ok(ctx)) {
        return AEAD_ERR_STATE;
    }
    if (nblocks == 0u) {
        return AEAD_OK;
    }
    if (in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (nblocks > ((size_t)-1) / (size_t)AEAD_IDEA_BLOCK_SIZE) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (in != out && aead_ranges_overlap(in,
                                        nblocks * (size_t)AEAD_IDEA_BLOCK_SIZE,
                                        out,
                                        nblocks * (size_t)AEAD_IDEA_BLOCK_SIZE)
                            != 0) {
        return AEAD_ERR_OVERLAP;
    }
    for (i = 0u; i < nblocks; i++) {
        uint8_t tmp[AEAD_IDEA_BLOCK_SIZE];
        size_t off = i * (size_t)AEAD_IDEA_BLOCK_SIZE;

        aead_idea_crypt(ctx, decrypt, in + off, tmp);
        memcpy(out + off, tmp, sizeof(tmp));
        aead_secure_zero(tmp, sizeof(tmp));
    }
    return AEAD_OK;
}

aead_status aead_idea_encrypt_blocks(const aead_idea_key *ctx,
                                     const uint8_t *in, uint8_t *out,
                                     size_t nblocks)
{
    return aead_idea_many(ctx, 0, in, out, nblocks);
}

aead_status aead_idea_decrypt_blocks(const aead_idea_key *ctx,
                                     const uint8_t *in, uint8_t *out,
                                     size_t nblocks)
{
    return aead_idea_many(ctx, 1, in, out, nblocks);
}

static aead_status aead_idea_ecb(const aead_idea_key *ctx, int decrypt,
                                 const uint8_t *in, size_t len, uint8_t *out,
                                 size_t out_cap)
{
    if (len == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if ((len % (size_t)AEAD_IDEA_BLOCK_SIZE) != 0u) {
        return AEAD_ERR_INCOMPLETE_BLOCK;
    }
    if (out_cap < len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    return aead_idea_many(ctx, decrypt, in, out,
                          len / (size_t)AEAD_IDEA_BLOCK_SIZE);
}

aead_status aead_idea_ecb_encrypt(const aead_idea_key *ctx, const uint8_t *in,
                                  size_t len, uint8_t *out, size_t out_cap)
{
    return aead_idea_ecb(ctx, 0, in, len, out, out_cap);
}

aead_status aead_idea_ecb_decrypt(const aead_idea_key *ctx, const uint8_t *in,
                                  size_t len, uint8_t *out, size_t out_cap)
{
    return aead_idea_ecb(ctx, 1, in, len, out, out_cap);
}
