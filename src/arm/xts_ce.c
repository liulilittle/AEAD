/*
 * xts_ce.c -- bulk AES-XTS for AArch64 using the Crypto Extensions.
 *
 * Why this exists: the portable XTS path calls the block primitive once per
 * 16-byte block through a backend function pointer and XORs the tweak with a
 * byte-at-a-time loop.  On x86 that measured 22.5x slower than OpenSSL on
 * 64 KiB.  The same structural defect exists on AArch64, and AES-XTS is
 * embarrassingly parallel: block i uses tweak alpha^i * T0, which does not
 * depend on any data.
 *
 * Eight blocks are processed per iteration (eight uint8x16_t in flight), which
 * is what fills the AESE/AESMC pipeline: each block's chain is 10-14 rounds of
 * dependent AES instructions, so one block alone leaves the pipeline idle.
 *
 * The tweak is a 128-bit LITTLE-ENDIAN integer (IEEE 1619 / CAVP encoding):
 * multiplying by alpha shifts toward HIGHER byte indices and folds 0x87 into
 * BYTE 0.  This is deliberately not the SP 800-38B big-endian dbl() used by
 * CMAC/OCB: same polynomial, opposite byte order.  Getting it backwards still
 * round-trips, which is why only the KATs catch it.
 *
 * Contract (mirrors aead_xts_bulk_fn): `len` is a multiple of 16, `tweak` is
 * the tweak for the first block and is advanced in place past the last block
 * processed, `rk` is the standard round-key schedule, `decrypt` selects E or D
 * for the data transform (the tweak is always applied by XOR on both sides),
 * and `in == out` is legal.
 *
 * Copyright waived (CC0-1.0).
 */

#include "../core/aead_internal.h"
#include "aead_arm_internal.h"
#include "../../include/aead/aead_common.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(__ARM_FEATURE_CRYPTO) && (__ARM_FEATURE_CRYPTO != 0)
#  include <arm_neon.h>
#  define AEAD_ARM_XTS_CE 1
#else
#  define AEAD_ARM_XTS_CE 0
#endif

#if AEAD_ARM_XTS_CE

#define XTS_CE_LANES 8u

/* alpha * t, in place.  See the file comment for the byte order. */
static void xts_ce_mul_alpha(uint8_t t[16])
{
    uint32_t msb = (uint32_t)t[15] >> 7;
    uint32_t res = 0x87u & (0u - msb);
    uint32_t carry = 0u;
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        uint32_t v = ((uint32_t)t[i] << 1) | carry;

        t[i] = (uint8_t)v;
        carry = v >> 8;
    }
    t[0] = (uint8_t)(t[0] ^ (uint8_t)res);
}

/* One (AESE, AESMC) round, matching aes_ce.c's chain exactly. */
#define XTS_CE_ROUND(s, off) \
    (s) = vaesmcq_u8(vaeseq_u8((s), vld1q_u8(rk + (off))))

static uint8x16_t xts_ce_encrypt(uint8x16_t s, const uint8_t *rk,
                                 unsigned rounds)
{
    unsigned r;

    for (r = 0u; r + 1u < rounds; r++) {
        XTS_CE_ROUND(s, 16u * r);
    }
    s = vaeseq_u8(s, vld1q_u8(rk + 16u * (size_t)(rounds - 1u)));
    return veorq_u8(s, vld1q_u8(rk + 16u * (size_t)rounds));
}

/* Build the equivalent-inverse-cipher key schedule, exactly as aes_ce.c does:
 * dk[0] = rk[rounds], dk[i] = AESIMC(rk[rounds-i]), dk[rounds] = rk[0].
 * Using the forward schedule directly in the decrypt chain produces a
 * round-tripping-but-wrong ciphertext, which is why the CAVP vectors (not the
 * round trip) are the guard. */
static void xts_ce_make_dec_rk(uint8_t dk[AEAD_AES_RK_BYTES],
                               const uint8_t *rk, unsigned rounds)
{
    unsigned i;

    vst1q_u8(dk, vld1q_u8(rk + 16u * (size_t)rounds));
    for (i = 1u; i < rounds; i++) {
        vst1q_u8(dk + 16u * (size_t)i,
                 vaesimcq_u8(vld1q_u8(rk + 16u * (size_t)(rounds - i))));
    }
    vst1q_u8(dk + 16u * (size_t)rounds, vld1q_u8(rk));
}

static uint8x16_t xts_ce_decrypt(uint8x16_t s, const uint8_t *dk,
                                 unsigned rounds)
{
    unsigned i;

    s = vaesimcq_u8(vaesdq_u8(s, vld1q_u8(dk)));
    for (i = 1u; i + 1u < rounds; i++) {
        s = vaesimcq_u8(vaesdq_u8(s, vld1q_u8(dk + 16u * (size_t)i)));
    }
    s = vaesdq_u8(s, vld1q_u8(dk + 16u * (size_t)(rounds - 1u)));
    return veorq_u8(s, vld1q_u8(dk + 16u * (size_t)rounds));
}

void aead_xts_ce_bulk(uint8_t *out, const uint8_t *in, size_t len,
                      uint8_t tweak[16], const uint8_t *rk, unsigned rounds,
                      int decrypt)
{
    uint8_t dk[AEAD_AES_RK_BYTES];
    const uint8_t *key = rk;
    size_t off = 0u;

    if (rounds != 10u && rounds != 12u && rounds != 14u) {
        /* Not a shape this kernel knows; the caller only reaches a non-NULL
         * slot for AES, but stay safe rather than index out of range. */
        return;
    }
    if (decrypt) {
        xts_ce_make_dec_rk(dk, rk, rounds);
        key = dk;
    }

    while (off + XTS_CE_LANES * 16u <= len) {
        uint8_t t[XTS_CE_LANES][16];
        uint8x16_t v[XTS_CE_LANES];
        unsigned i;

        for (i = 0u; i < XTS_CE_LANES; i++) {
            memcpy(t[i], tweak, 16u);
            xts_ce_mul_alpha(tweak);
        }
        for (i = 0u; i < XTS_CE_LANES; i++) {
            uint8x16_t tw = vld1q_u8(t[i]);

            v[i] = veorq_u8(vld1q_u8(in + off + 16u * i), tw);
        }
        for (i = 0u; i < XTS_CE_LANES; i++) {
            v[i] = decrypt ? xts_ce_decrypt(v[i], key, rounds)
                           : xts_ce_encrypt(v[i], key, rounds);
        }
        for (i = 0u; i < XTS_CE_LANES; i++) {
            uint8x16_t tw = vld1q_u8(t[i]);

            vst1q_u8(out + off + 16u * i, veorq_u8(v[i], tw));
        }
        aead_secure_zero(t, sizeof(t));
        off += XTS_CE_LANES * 16u;
    }

    /* Tail: fewer than eight blocks left. */
    while (off + 16u <= len) {
        uint8x16_t tw = vld1q_u8(tweak);
        uint8x16_t v = veorq_u8(vld1q_u8(in + off), tw);

        v = decrypt ? xts_ce_decrypt(v, key, rounds)
                    : xts_ce_encrypt(v, key, rounds);
        vst1q_u8(out + off, veorq_u8(v, tw));
        xts_ce_mul_alpha(tweak);
        off += 16u;
    }

    aead_secure_zero(dk, sizeof(dk));
}

#else /* no crypto extension in this translation unit */

void aead_xts_ce_bulk(uint8_t *out, const uint8_t *in, size_t len,
                      uint8_t tweak[16], const uint8_t *rk, unsigned rounds,
                      int decrypt)
{
    (void)out;
    (void)in;
    (void)len;
    (void)tweak;
    (void)rk;
    (void)rounds;
    (void)decrypt;
}

#endif /* __ARM_FEATURE_CRYPTO */
