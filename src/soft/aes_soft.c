/*
 * aes_soft.c -- portable AES-128/192/256 (FIPS-197), table-free.
 *
 * M73 requires the portable AES path to be free of the 256-byte T-tables that
 * turn a cache-timing attacker into a key-recovery oracle.  This file therefore
 * computes SubBytes arithmetically:
 *
 *   S(x) = A(inv(x)) ^ 0x63
 *
 * where inv() is the multiplicative inverse in GF(2^8) modulo
 * x^8 + x^4 + x^3 + x + 1 (0x11b), computed as x^254 by a fixed square-and-
 * multiply chain.  Every step is branch-free and every loop bound is a
 * compile-time constant, so the running time of a block operation is a function
 * of the round count only.
 *
 * This is the SLOW path by design: it is the fallback that must be correct and
 * side-channel-safe, not the one that must be fast.  Accelerated backends
 * replace it wholesale.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* GF(2^8) arithmetic, branch-free                                      */
/* ------------------------------------------------------------------ */

#define AEAD_AES_POLY 0x1bu

/* Multiply by x in GF(2^8). */
static uint8_t aead_aes_xtime(uint8_t x)
{
    uint32_t hi = (uint32_t)(x >> 7);

    return (uint8_t)((((uint32_t)x << 1) & 0xffu) ^ (AEAD_AES_POLY & (0u - hi)));
}

/* Constant-time GF(2^8) multiply: eight unconditional rounds. */
static uint8_t aead_aes_gmul(uint8_t a, uint8_t b)
{
    uint32_t acc = 0u;
    uint32_t aa = (uint32_t)a;
    uint32_t bb = (uint32_t)b;
    unsigned i;

    for (i = 0u; i < 8u; i++) {
        uint32_t bit = bb & 1u;
        uint32_t hi;

        acc ^= aa & (0u - bit);
        hi = (aa >> 7) & 1u;
        aa = ((aa << 1) & 0xffu) ^ (AEAD_AES_POLY & (0u - hi));
        bb >>= 1;
    }
    return (uint8_t)acc;
}

/* Multiplicative inverse: a^254, with a^0 mapped to 0 as AES requires.
 *
 * 254 = 2 + 4 + 8 + 16 + 32 + 64 + 128, so a^254 is the product of the seven
 * squares a^2 .. a^128.  Building the powers by repeated squaring and the
 * product as a balanced tree gives a critical path of ~10 multiplications
 * instead of the 15 of the plain square-and-multiply chain (254 = 0b11111110),
 * while staying branch-free and table-free.  A 256-byte S-box table would be
 * faster still but is exactly what M73 forbids, because the lookup index is
 * key-dependent. */
static uint8_t aead_aes_inv(uint8_t a)
{
    uint8_t a2 = aead_aes_gmul(a, a);
    uint8_t a4 = aead_aes_gmul(a2, a2);
    uint8_t a8 = aead_aes_gmul(a4, a4);
    uint8_t a16 = aead_aes_gmul(a8, a8);
    uint8_t a32 = aead_aes_gmul(a16, a16);
    uint8_t a64 = aead_aes_gmul(a32, a32);
    uint8_t a128 = aead_aes_gmul(a64, a64);
    uint8_t lo = aead_aes_gmul(a2, a4);
    uint8_t mid = aead_aes_gmul(a8, a16);
    uint8_t hi = aead_aes_gmul(a32, a64);
    uint8_t p1 = aead_aes_gmul(lo, mid);
    uint8_t p2 = aead_aes_gmul(hi, a128);

    return aead_aes_gmul(p1, p2);
}

/* Rotate a byte left by n bits (n in 1..7). */
static uint8_t aead_rotl8(uint8_t x, unsigned n)
{
    return (uint8_t)(((uint32_t)x << n) | ((uint32_t)x >> (8u - n)));
}

static uint8_t aead_aes_sbox(uint8_t x)
{
    uint8_t b = aead_aes_inv(x);

    return (uint8_t)(b ^ aead_rotl8(b, 1u) ^ aead_rotl8(b, 2u) ^
                     aead_rotl8(b, 3u) ^ aead_rotl8(b, 4u) ^ 0x63u);
}

static uint8_t aead_aes_inv_sbox(uint8_t x)
{
    uint8_t y = (uint8_t)(aead_rotl8(x, 1u) ^ aead_rotl8(x, 3u) ^
                          aead_rotl8(x, 6u) ^ 0x05u);

    return aead_aes_inv(y);
}

/* ------------------------------------------------------------------ */
/* Round transformations                                                */
/* ------------------------------------------------------------------ */

static void aead_aes_sub_bytes(uint8_t s[16])
{
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        s[i] = aead_aes_sbox(s[i]);
    }
}

static void aead_aes_inv_sub_bytes(uint8_t s[16])
{
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        s[i] = aead_aes_inv_sbox(s[i]);
    }
}

/* State is column-major: byte (4*c + r) is row r, column c. */
static void aead_aes_shift_rows(uint8_t s[16])
{
    uint8_t t;

    /* row 1: rotate left by 1 */
    t = s[1];
    s[1] = s[5];
    s[5] = s[9];
    s[9] = s[13];
    s[13] = t;

    /* row 2: rotate left by 2 */
    t = s[2];
    s[2] = s[10];
    s[10] = t;
    t = s[6];
    s[6] = s[14];
    s[14] = t;

    /* row 3: rotate left by 3 (== right by 1) */
    t = s[15];
    s[15] = s[11];
    s[11] = s[7];
    s[7] = s[3];
    s[3] = t;
}

static void aead_aes_inv_shift_rows(uint8_t s[16])
{
    uint8_t t;

    /* row 1: rotate right by 1 */
    t = s[13];
    s[13] = s[9];
    s[9] = s[5];
    s[5] = s[1];
    s[1] = t;

    /* row 2: rotate right by 2 */
    t = s[2];
    s[2] = s[10];
    s[10] = t;
    t = s[6];
    s[6] = s[14];
    s[14] = t;

    /* row 3: rotate right by 3 (== left by 1) */
    t = s[3];
    s[3] = s[7];
    s[7] = s[11];
    s[11] = s[15];
    s[15] = t;
}

static void aead_aes_mix_columns(uint8_t s[16])
{
    unsigned c;

    for (c = 0u; c < 4u; c++) {
        uint8_t *col = s + 4u * c;
        uint8_t a0 = col[0];
        uint8_t a1 = col[1];
        uint8_t a2 = col[2];
        uint8_t a3 = col[3];
        uint8_t all = (uint8_t)(a0 ^ a1 ^ a2 ^ a3);

        col[0] = (uint8_t)(a0 ^ all ^ aead_aes_xtime((uint8_t)(a0 ^ a1)));
        col[1] = (uint8_t)(a1 ^ all ^ aead_aes_xtime((uint8_t)(a1 ^ a2)));
        col[2] = (uint8_t)(a2 ^ all ^ aead_aes_xtime((uint8_t)(a2 ^ a3)));
        col[3] = (uint8_t)(a3 ^ all ^ aead_aes_xtime((uint8_t)(a3 ^ a0)));
    }
}

/* Multiply one byte by 9, 11, 13 or 14 using xtime only. */
static uint8_t aead_aes_mul14(uint8_t a)
{
    uint8_t x2 = aead_aes_xtime(a);
    uint8_t x4 = aead_aes_xtime(x2);
    uint8_t x8 = aead_aes_xtime(x4);

    return (uint8_t)(x8 ^ x4 ^ x2);
}

static uint8_t aead_aes_mul11(uint8_t a)
{
    uint8_t x2 = aead_aes_xtime(a);
    uint8_t x4 = aead_aes_xtime(x2);
    uint8_t x8 = aead_aes_xtime(x4);

    return (uint8_t)(x8 ^ x2 ^ a);
}

static uint8_t aead_aes_mul13(uint8_t a)
{
    uint8_t x2 = aead_aes_xtime(a);
    uint8_t x4 = aead_aes_xtime(x2);
    uint8_t x8 = aead_aes_xtime(x4);

    return (uint8_t)(x8 ^ x4 ^ a);
}

static uint8_t aead_aes_mul9(uint8_t a)
{
    uint8_t x2 = aead_aes_xtime(a);
    uint8_t x4 = aead_aes_xtime(x2);
    uint8_t x8 = aead_aes_xtime(x4);

    return (uint8_t)(x8 ^ a);
}

static void aead_aes_inv_mix_columns(uint8_t s[16])
{
    unsigned c;

    for (c = 0u; c < 4u; c++) {
        uint8_t *col = s + 4u * c;
        uint8_t a0 = col[0];
        uint8_t a1 = col[1];
        uint8_t a2 = col[2];
        uint8_t a3 = col[3];

        col[0] = (uint8_t)(aead_aes_mul14(a0) ^ aead_aes_mul11(a1) ^
                           aead_aes_mul13(a2) ^ aead_aes_mul9(a3));
        col[1] = (uint8_t)(aead_aes_mul9(a0) ^ aead_aes_mul14(a1) ^
                           aead_aes_mul11(a2) ^ aead_aes_mul13(a3));
        col[2] = (uint8_t)(aead_aes_mul13(a0) ^ aead_aes_mul9(a1) ^
                           aead_aes_mul14(a2) ^ aead_aes_mul11(a3));
        col[3] = (uint8_t)(aead_aes_mul11(a0) ^ aead_aes_mul13(a1) ^
                           aead_aes_mul9(a2) ^ aead_aes_mul14(a3));
    }
}

static void aead_aes_add_round_key(uint8_t s[16], const uint8_t *rk)
{
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        s[i] = (uint8_t)(s[i] ^ rk[i]);
    }
}

/* ------------------------------------------------------------------ */
/* Key schedule                                                        */
/* ------------------------------------------------------------------ */

void aead_aes_expand_key(uint8_t *rk, const uint8_t *key, size_t key_len,
                         unsigned *rounds)
{
    static const uint8_t rcon[11] = {
        0x00u, 0x01u, 0x02u, 0x04u, 0x08u, 0x10u,
        0x20u, 0x40u, 0x80u, 0x1bu, 0x36u
    };
    unsigned nk = (unsigned)(key_len / 4u);   /* 4, 6 or 8 */
    unsigned nr = nk + 6u;                    /* 10, 12 or 14 */
    unsigned total = 4u * (nr + 1u);          /* 44, 52 or 60 words */
    unsigned i;

    for (i = 0u; i < (unsigned)key_len; i++) {
        rk[i] = key[i];
    }

    for (i = nk; i < total; i++) {
        uint8_t t[4];
        unsigned j;

        t[0] = rk[(i - 1u) * 4u + 0u];
        t[1] = rk[(i - 1u) * 4u + 1u];
        t[2] = rk[(i - 1u) * 4u + 2u];
        t[3] = rk[(i - 1u) * 4u + 3u];

        if (i % nk == 0u) {
            uint8_t first = t[0];

            t[0] = aead_aes_sbox(t[1]);
            t[1] = aead_aes_sbox(t[2]);
            t[2] = aead_aes_sbox(t[3]);
            t[3] = aead_aes_sbox(first);
            t[0] = (uint8_t)(t[0] ^ rcon[i / nk]);
        } else if (nk > 6u && (i % nk) == 4u) {
            for (j = 0u; j < 4u; j++) {
                t[j] = aead_aes_sbox(t[j]);
            }
        }

        for (j = 0u; j < 4u; j++) {
            rk[i * 4u + j] = (uint8_t)(rk[(i - nk) * 4u + j] ^ t[j]);
        }
    }

    *rounds = nr;
}

/* ------------------------------------------------------------------ */
/* Block operations                                                    */
/* ------------------------------------------------------------------ */

void aead_aes_encrypt_block_soft(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk, unsigned rounds)
{
    uint8_t s[16];
    unsigned r;
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        s[i] = in[i];
    }
    aead_aes_add_round_key(s, rk);
    for (r = 1u; r < rounds; r++) {
        aead_aes_sub_bytes(s);
        aead_aes_shift_rows(s);
        aead_aes_mix_columns(s);
        aead_aes_add_round_key(s, rk + 16u * r);
    }
    aead_aes_sub_bytes(s);
    aead_aes_shift_rows(s);
    aead_aes_add_round_key(s, rk + 16u * rounds);

    for (i = 0u; i < 16u; i++) {
        out[i] = s[i];
    }
}

void aead_aes_decrypt_block_soft(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk, unsigned rounds)
{
    uint8_t s[16];
    unsigned r;
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        s[i] = in[i];
    }
    aead_aes_add_round_key(s, rk + 16u * rounds);
    for (r = rounds; r > 1u; r--) {
        aead_aes_inv_shift_rows(s);
        aead_aes_inv_sub_bytes(s);
        aead_aes_add_round_key(s, rk + 16u * (r - 1u));
        aead_aes_inv_mix_columns(s);
    }
    aead_aes_inv_shift_rows(s);
    aead_aes_inv_sub_bytes(s);
    aead_aes_add_round_key(s, rk);

    for (i = 0u; i < 16u; i++) {
        out[i] = s[i];
    }
}

/* ------------------------------------------------------------------ */
/* Counter and CBC                                                     */
/* ------------------------------------------------------------------ */

void aead_aes_inc_ctr(uint8_t ctr[16])
{
    int i;

    for (i = 15; i >= 0; i--) {
        ctr[i] = (uint8_t)(ctr[i] + 1u);
        if (ctr[i] != 0u) {
            break;
        }
    }
}

void aead_aes_ctr_soft(uint8_t *out, const uint8_t *in, size_t len,
                       uint8_t ctr[16], const uint8_t *rk, unsigned rounds)
{
    uint8_t ks[16];
    size_t off = 0u;

    while (off < len) {
        size_t n = len - off;
        size_t i;

        if (n > 16u) {
            n = 16u;
        }
        aead_aes_encrypt_block_soft(ks, ctr, rk, rounds);
        for (i = 0u; i < n; i++) {
            out[off + i] = (uint8_t)(in[off + i] ^ ks[i]);
        }
        aead_aes_inc_ctr(ctr);
        off += n;
    }
    aead_secure_zero(ks, sizeof(ks));
}

void aead_aes_cbc_encrypt_soft(uint8_t *out, const uint8_t *in, size_t len,
                               uint8_t iv[16], const uint8_t *rk,
                               unsigned rounds)
{
    uint8_t chain[16];
    size_t off;

    memcpy(chain, iv, 16u);
    for (off = 0u; off + 16u <= len; off += 16u) {
        uint8_t block[16];
        unsigned i;

        for (i = 0u; i < 16u; i++) {
            block[i] = (uint8_t)(in[off + i] ^ chain[i]);
        }
        aead_aes_encrypt_block_soft(chain, block, rk, rounds);
        for (i = 0u; i < 16u; i++) {
            out[off + i] = chain[i];
        }
        aead_secure_zero(block, sizeof(block));
    }
    memcpy(iv, chain, 16u);
    aead_secure_zero(chain, sizeof(chain));
}

void aead_aes_cbc_decrypt_soft(uint8_t *out, const uint8_t *in, size_t len,
                               uint8_t iv[16], const uint8_t *rk,
                               unsigned rounds)
{
    uint8_t chain[16];
    size_t off;

    memcpy(chain, iv, 16u);
    for (off = 0u; off + 16u <= len; off += 16u) {
        uint8_t block[16];
        uint8_t next[16];
        unsigned i;

        memcpy(next, in + off, 16u);
        aead_aes_decrypt_block_soft(block, next, rk, rounds);
        for (i = 0u; i < 16u; i++) {
            out[off + i] = (uint8_t)(block[i] ^ chain[i]);
        }
        memcpy(chain, next, 16u);
        aead_secure_zero(block, sizeof(block));
    }
    memcpy(iv, chain, 16u);
    aead_secure_zero(chain, sizeof(chain));
}
