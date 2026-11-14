/*
 * aes_ilp.c -- SP4 shared AES: four blocks per round, table-free.
 *
 * The portable AES (src/soft/aes_soft.c) computes SubBytes arithmetically
 * (S(x) = A(inv(x)) ^ 0x63) so that no key-dependent table is touched.  That
 * makes it constant-time but slow: the GF(2^8) inverse is a ~10-multiplication
 * chain, and one block's chain is serial.
 *
 * This file keeps the exact same arithmetic S-box and the exact same round
 * structure, so its output is byte-identical to aead_aes_encrypt_block_soft()
 * for every key length.  The only change is that four independent blocks are
 * advanced side by side, so the latency of the inverse chain of one block is
 * hidden by the other three.  No table is introduced, so the constant-time
 * property of the portable path is preserved.
 *
 * The hot path is CTR (GCM, CCM, EAX and OCB reach AES through it) and CBC
 * decryption, which is also parallel.  CBC encryption is serial and delegates
 * to the portable kernel; the single-block entry points do too, because a
 * four-block core would spend three quarters of its work on padding.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_sp4_internal.h"
#include "../core/aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* GF(2^8) arithmetic, identical to src/soft/aes_soft.c                */
/* ------------------------------------------------------------------ */

#define SP4_AES_POLY 0x1bu

static uint8_t sp4_xtime(uint8_t x)
{
    uint32_t hi = (uint32_t)(x >> 7);

    return (uint8_t)((((uint32_t)x << 1) & 0xffu) ^ (SP4_AES_POLY & (0u - hi)));
}

static uint8_t sp4_gmul(uint8_t a, uint8_t b)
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
        aa = ((aa << 1) & 0xffu) ^ (SP4_AES_POLY & (0u - hi));
        bb >>= 1;
    }
    return (uint8_t)acc;
}

static uint8_t sp4_inv(uint8_t a)
{
    uint8_t a2 = sp4_gmul(a, a);
    uint8_t a4 = sp4_gmul(a2, a2);
    uint8_t a8 = sp4_gmul(a4, a4);
    uint8_t a16 = sp4_gmul(a8, a8);
    uint8_t a32 = sp4_gmul(a16, a16);
    uint8_t a64 = sp4_gmul(a32, a32);
    uint8_t a128 = sp4_gmul(a64, a64);
    uint8_t lo = sp4_gmul(a2, a4);
    uint8_t mid = sp4_gmul(a8, a16);
    uint8_t hi = sp4_gmul(a32, a64);
    uint8_t p1 = sp4_gmul(lo, mid);
    uint8_t p2 = sp4_gmul(hi, a128);

    return sp4_gmul(p1, p2);
}

static uint8_t sp4_rotl8(uint8_t x, unsigned n)
{
    return (uint8_t)(((uint32_t)x << n) | ((uint32_t)x >> (8u - n)));
}

static uint8_t sp4_sbox(uint8_t x)
{
    uint8_t b = sp4_inv(x);

    return (uint8_t)(b ^ sp4_rotl8(b, 1u) ^ sp4_rotl8(b, 2u) ^
                     sp4_rotl8(b, 3u) ^ sp4_rotl8(b, 4u) ^ 0x63u);
}

static uint8_t sp4_inv_sbox(uint8_t x)
{
    uint8_t y = (uint8_t)(sp4_rotl8(x, 1u) ^ sp4_rotl8(x, 3u) ^
                          sp4_rotl8(x, 6u) ^ 0x05u);

    return sp4_inv(y);
}

static uint8_t sp4_mul14(uint8_t a)
{
    uint8_t x2 = sp4_xtime(a);
    uint8_t x4 = sp4_xtime(x2);
    uint8_t x8 = sp4_xtime(x4);

    return (uint8_t)(x8 ^ x4 ^ x2);
}

static uint8_t sp4_mul11(uint8_t a)
{
    uint8_t x2 = sp4_xtime(a);
    uint8_t x4 = sp4_xtime(x2);
    uint8_t x8 = sp4_xtime(x4);

    return (uint8_t)(x8 ^ x2 ^ a);
}

static uint8_t sp4_mul13(uint8_t a)
{
    uint8_t x2 = sp4_xtime(a);
    uint8_t x4 = sp4_xtime(x2);
    uint8_t x8 = sp4_xtime(x4);

    return (uint8_t)(x8 ^ x4 ^ a);
}

static uint8_t sp4_mul9(uint8_t a)
{
    uint8_t x2 = sp4_xtime(a);
    uint8_t x4 = sp4_xtime(x2);
    uint8_t x8 = sp4_xtime(x4);

    return (uint8_t)(x8 ^ a);
}

/* ------------------------------------------------------------------ */
/* Four-block round core                                               */
/* ------------------------------------------------------------------ */

#define SP4_SHIFT4(s)                                                        \
    do {                                                                     \
        uint8_t _t;                                                          \
        _t = (s)[1]; (s)[1] = (s)[5]; (s)[5] = (s)[9]; (s)[9] = (s)[13];     \
        (s)[13] = _t;                                                        \
        _t = (s)[2]; (s)[2] = (s)[10]; (s)[10] = _t;                         \
        _t = (s)[6]; (s)[6] = (s)[14]; (s)[14] = _t;                         \
        _t = (s)[15]; (s)[15] = (s)[11]; (s)[11] = (s)[7]; (s)[7] = (s)[3];  \
        (s)[3] = _t;                                                         \
    } while (0)

#define SP4_INV_SHIFT4(s)                                                    \
    do {                                                                     \
        uint8_t _t;                                                          \
        _t = (s)[13]; (s)[13] = (s)[9]; (s)[9] = (s)[5]; (s)[5] = (s)[1];    \
        (s)[1] = _t;                                                         \
        _t = (s)[2]; (s)[2] = (s)[10]; (s)[10] = _t;                         \
        _t = (s)[6]; (s)[6] = (s)[14]; (s)[14] = _t;                         \
        _t = (s)[3]; (s)[3] = (s)[7]; (s)[7] = (s)[11]; (s)[11] = (s)[15];   \
        (s)[15] = _t;                                                        \
    } while (0)

#define SP4_MIX4(s)                                                          \
    do {                                                                     \
        unsigned _c;                                                         \
        for (_c = 0u; _c < 4u; _c++) {                                       \
            uint8_t *_col = (s) + 4u * _c;                                   \
            uint8_t _a0 = _col[0];                                           \
            uint8_t _a1 = _col[1];                                           \
            uint8_t _a2 = _col[2];                                           \
            uint8_t _a3 = _col[3];                                           \
            uint8_t _all = (uint8_t)(_a0 ^ _a1 ^ _a2 ^ _a3);                 \
            _col[0] = (uint8_t)(_a0 ^ _all ^ sp4_xtime((uint8_t)(_a0 ^ _a1)));\
            _col[1] = (uint8_t)(_a1 ^ _all ^ sp4_xtime((uint8_t)(_a1 ^ _a2)));\
            _col[2] = (uint8_t)(_a2 ^ _all ^ sp4_xtime((uint8_t)(_a2 ^ _a3)));\
            _col[3] = (uint8_t)(_a3 ^ _all ^ sp4_xtime((uint8_t)(_a3 ^ _a0)));\
        }                                                                    \
    } while (0)

#define SP4_INV_MIX4(s)                                                      \
    do {                                                                     \
        unsigned _c;                                                         \
        for (_c = 0u; _c < 4u; _c++) {                                       \
            uint8_t *_col = (s) + 4u * _c;                                   \
            uint8_t _a0 = _col[0];                                           \
            uint8_t _a1 = _col[1];                                           \
            uint8_t _a2 = _col[2];                                           \
            uint8_t _a3 = _col[3];                                           \
            _col[0] = (uint8_t)(sp4_mul14(_a0) ^ sp4_mul11(_a1) ^            \
                               sp4_mul13(_a2) ^ sp4_mul9(_a3));              \
            _col[1] = (uint8_t)(sp4_mul9(_a0) ^ sp4_mul14(_a1) ^             \
                               sp4_mul11(_a2) ^ sp4_mul13(_a3));             \
            _col[2] = (uint8_t)(sp4_mul13(_a0) ^ sp4_mul9(_a1) ^             \
                               sp4_mul14(_a2) ^ sp4_mul11(_a3));             \
            _col[3] = (uint8_t)(sp4_mul11(_a0) ^ sp4_mul13(_a1) ^            \
                               sp4_mul9(_a2) ^ sp4_mul14(_a3));              \
        }                                                                    \
    } while (0)

#define SP4_ADD_RK4(s, off)                                                  \
    do {                                                                     \
        unsigned _j;                                                         \
        for (_j = 0u; _j < 16u; _j++) {                                      \
            (s)[_j] = (uint8_t)((s)[_j] ^ (rk)[(off) + _j]);                 \
        }                                                                    \
    } while (0)

#define SP4_ROUND_ENC4(s0, s1, s2, s3, off)                                 \
    do {                                                                     \
        unsigned _i;                                                         \
        for (_i = 0u; _i < 16u; _i++) {                                      \
            (s0)[_i] = sp4_sbox((s0)[_i]);                                   \
            (s1)[_i] = sp4_sbox((s1)[_i]);                                   \
            (s2)[_i] = sp4_sbox((s2)[_i]);                                   \
            (s3)[_i] = sp4_sbox((s3)[_i]);                                   \
        }                                                                    \
        SP4_SHIFT4(s0); SP4_SHIFT4(s1); SP4_SHIFT4(s2); SP4_SHIFT4(s3);      \
        SP4_MIX4(s0); SP4_MIX4(s1); SP4_MIX4(s2); SP4_MIX4(s3);              \
        SP4_ADD_RK4(s0, off); SP4_ADD_RK4(s1, off);                         \
        SP4_ADD_RK4(s2, off); SP4_ADD_RK4(s3, off);                         \
    } while (0)

#define SP4_ROUND_DEC4(s0, s1, s2, s3, off)                                 \
    do {                                                                     \
        unsigned _i;                                                         \
        for (_i = 0u; _i < 16u; _i++) {                                      \
            (s0)[_i] = sp4_inv_sbox((s0)[_i]);                               \
            (s1)[_i] = sp4_inv_sbox((s1)[_i]);                               \
            (s2)[_i] = sp4_inv_sbox((s2)[_i]);                               \
            (s3)[_i] = sp4_inv_sbox((s3)[_i]);                               \
        }                                                                    \
        SP4_INV_SHIFT4(s0); SP4_INV_SHIFT4(s1);                              \
        SP4_INV_SHIFT4(s2); SP4_INV_SHIFT4(s3);                              \
        SP4_ADD_RK4(s0, off); SP4_ADD_RK4(s1, off);                         \
        SP4_ADD_RK4(s2, off); SP4_ADD_RK4(s3, off);                         \
        SP4_INV_MIX4(s0); SP4_INV_MIX4(s1);                                  \
        SP4_INV_MIX4(s2); SP4_INV_MIX4(s3);                                  \
    } while (0)

#define SP4_FINAL_ENC4(s0, s1, s2, s3, off)                                 \
    do {                                                                     \
        unsigned _i;                                                         \
        for (_i = 0u; _i < 16u; _i++) {                                      \
            (s0)[_i] = sp4_sbox((s0)[_i]);                                   \
            (s1)[_i] = sp4_sbox((s1)[_i]);                                   \
            (s2)[_i] = sp4_sbox((s2)[_i]);                                   \
            (s3)[_i] = sp4_sbox((s3)[_i]);                                   \
        }                                                                    \
        SP4_SHIFT4(s0); SP4_SHIFT4(s1); SP4_SHIFT4(s2); SP4_SHIFT4(s3);      \
        SP4_ADD_RK4(s0, off); SP4_ADD_RK4(s1, off);                         \
        SP4_ADD_RK4(s2, off); SP4_ADD_RK4(s3, off);                         \
    } while (0)

#define SP4_FINAL_DEC4(s0, s1, s2, s3, off)                                 \
    do {                                                                     \
        unsigned _i;                                                         \
        for (_i = 0u; _i < 16u; _i++) {                                      \
            (s0)[_i] = sp4_inv_sbox((s0)[_i]);                               \
            (s1)[_i] = sp4_inv_sbox((s1)[_i]);                               \
            (s2)[_i] = sp4_inv_sbox((s2)[_i]);                               \
            (s3)[_i] = sp4_inv_sbox((s3)[_i]);                               \
        }                                                                    \
        SP4_INV_SHIFT4(s0); SP4_INV_SHIFT4(s1);                              \
        SP4_INV_SHIFT4(s2); SP4_INV_SHIFT4(s3);                              \
        SP4_ADD_RK4(s0, off); SP4_ADD_RK4(s1, off);                         \
        SP4_ADD_RK4(s2, off); SP4_ADD_RK4(s3, off);                         \
    } while (0)

static void sp4_encrypt4(uint8_t s0[16], uint8_t s1[16], uint8_t s2[16],
                         uint8_t s3[16], const uint8_t *rk, unsigned rounds)
{
    unsigned r;

    SP4_ADD_RK4(s0, 0); SP4_ADD_RK4(s1, 0);
    SP4_ADD_RK4(s2, 0); SP4_ADD_RK4(s3, 0);

    for (r = 1u; r < rounds; r++) {
        SP4_ROUND_ENC4(s0, s1, s2, s3, 16u * r);
    }
    SP4_FINAL_ENC4(s0, s1, s2, s3, 16u * rounds);
}

static void sp4_decrypt4(uint8_t s0[16], uint8_t s1[16], uint8_t s2[16],
                         uint8_t s3[16], const uint8_t *rk, unsigned rounds)
{
    unsigned r;

    SP4_ADD_RK4(s0, 16u * rounds); SP4_ADD_RK4(s1, 16u * rounds);
    SP4_ADD_RK4(s2, 16u * rounds); SP4_ADD_RK4(s3, 16u * rounds);

    for (r = rounds; r > 1u; r--) {
        SP4_ROUND_DEC4(s0, s1, s2, s3, 16u * (r - 1u));
    }
    SP4_FINAL_DEC4(s0, s1, s2, s3, 0);
}

/* ------------------------------------------------------------------ */
/* Public kernels                                                      */
/* ------------------------------------------------------------------ */

void aead_sp4_aes_encrypt_block(uint8_t out[16], const uint8_t in[16],
                                const uint8_t *rk, unsigned rounds)
{
    aead_aes_encrypt_block_soft(out, in, rk, rounds);
}

void aead_sp4_aes_decrypt_block(uint8_t out[16], const uint8_t in[16],
                                const uint8_t *rk, unsigned rounds)
{
    aead_aes_decrypt_block_soft(out, in, rk, rounds);
}

void aead_sp4_aes_ctr(uint8_t *out, const uint8_t *in, size_t len,
                      uint8_t ctr[16], const uint8_t *rk, unsigned rounds)
{
    uint8_t c0[16], c1[16], c2[16], c3[16];
    size_t off = 0u;
    unsigned i;

    if (rounds != 10u && rounds != 12u && rounds != 14u) {
        aead_aes_ctr_soft(out, in, len, ctr, rk, rounds);
        return;
    }

    while (off + 64u <= len) {
        for (i = 0u; i < 16u; i++) {
            c0[i] = ctr[i];
        }
        aead_aes_inc_ctr(ctr);
        for (i = 0u; i < 16u; i++) {
            c1[i] = ctr[i];
        }
        aead_aes_inc_ctr(ctr);
        for (i = 0u; i < 16u; i++) {
            c2[i] = ctr[i];
        }
        aead_aes_inc_ctr(ctr);
        for (i = 0u; i < 16u; i++) {
            c3[i] = ctr[i];
        }
        aead_aes_inc_ctr(ctr);

        sp4_encrypt4(c0, c1, c2, c3, rk, rounds);

        for (i = 0u; i < 16u; i++) {
            out[off + i] = (uint8_t)(in[off + i] ^ c0[i]);
            out[off + 16u + i] = (uint8_t)(in[off + 16u + i] ^ c1[i]);
            out[off + 32u + i] = (uint8_t)(in[off + 32u + i] ^ c2[i]);
            out[off + 48u + i] = (uint8_t)(in[off + 48u + i] ^ c3[i]);
        }
        off += 64u;
    }

    while (off < len) {
        size_t n = len - off;
        uint8_t ks[16];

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
    aead_secure_zero(c0, sizeof(c0));
    aead_secure_zero(c1, sizeof(c1));
    aead_secure_zero(c2, sizeof(c2));
    aead_secure_zero(c3, sizeof(c3));
}

void aead_sp4_aes_cbc_encrypt(uint8_t *out, const uint8_t *in, size_t len,
                              uint8_t iv[16], const uint8_t *rk,
                              unsigned rounds)
{
    /* CBC encryption is serial: each block needs the previous ciphertext. */
    aead_aes_cbc_encrypt_soft(out, in, len, iv, rk, rounds);
}

void aead_sp4_aes_cbc_decrypt(uint8_t *out, const uint8_t *in, size_t len,
                              uint8_t iv[16], const uint8_t *rk,
                              unsigned rounds)
{
    uint8_t c0[16], c1[16], c2[16], c3[16];
    uint8_t next0[16], next1[16], next2[16], next3[16];
    uint8_t chain[16];
    size_t off = 0u;
    unsigned i;

    if (rounds != 10u && rounds != 12u && rounds != 14u) {
        aead_aes_cbc_decrypt_soft(out, in, len, iv, rk, rounds);
        return;
    }

    for (i = 0u; i < 16u; i++) {
        chain[i] = iv[i];
    }

    while (off + 64u <= len) {
        for (i = 0u; i < 16u; i++) {
            c0[i] = in[off + i];
            c1[i] = in[off + 16u + i];
            c2[i] = in[off + 32u + i];
            c3[i] = in[off + 48u + i];
            next0[i] = c0[i];
            next1[i] = c1[i];
            next2[i] = c2[i];
            next3[i] = c3[i];
        }
        sp4_decrypt4(c0, c1, c2, c3, rk, rounds);
        for (i = 0u; i < 16u; i++) {
            out[off + i] = (uint8_t)(c0[i] ^ chain[i]);
            out[off + 16u + i] = (uint8_t)(c1[i] ^ next0[i]);
            out[off + 32u + i] = (uint8_t)(c2[i] ^ next1[i]);
            out[off + 48u + i] = (uint8_t)(c3[i] ^ next2[i]);
            chain[i] = next3[i];
        }
        off += 64u;
    }

    while (off + 16u <= len) {
        uint8_t c[16];
        uint8_t ct[16];

        for (i = 0u; i < 16u; i++) {
            ct[i] = in[off + i];
        }
        aead_sp4_aes_decrypt_block(c, ct, rk, rounds);
        for (i = 0u; i < 16u; i++) {
            out[off + i] = (uint8_t)(c[i] ^ chain[i]);
            chain[i] = ct[i];
        }
        off += 16u;
    }

    for (i = 0u; i < 16u; i++) {
        iv[i] = chain[i];
    }
    aead_secure_zero(chain, sizeof(chain));
}
