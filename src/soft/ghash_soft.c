/*
 * ghash_soft.c -- portable GHASH (SP 800-38D) and POLYVAL (RFC 8452).
 *
 * GHASH is multiplication in GF(2^128) with the GCM bit order: bit 0 of the
 * block is the coefficient of x^0 in a reflected representation, and reduction
 * uses the constant 0xe1 in the top byte (0x87 in the non-reflected form).
 *
 * POLYVAL is the *opposite* convention: bits are taken most-significant first
 * and the reduction is applied at the low end.  RFC 8452 relates the two by
 *     POLYVAL(H, X_1..X_n) = ByteReverse(GHASH(mulX_GHASH(ByteReverse(H)), ...))
 * and an implementation that reuses the GHASH routine without that adjustment
 * produces a value that matches no RFC 8452 vector.  Both are implemented here
 * as independent routines so the distinction cannot be lost.
 *
 * Copyright waived (CC0-1.0).
 */

#include "../core/aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* GHASH: reflected bit order                                          */
/* ------------------------------------------------------------------ */

/* Multiply by x in GCM order: shift right one bit, and when the bit that falls
 * out is 1, xor the reduction polynomial's low byte into byte 0. */
void aead_ghash_mulx_soft(uint8_t block[16])
{
    uint32_t lsb = (uint32_t)(block[15] & 1u);
    uint32_t mask = 0u - lsb;    /* 0xffffffff when the lost bit was 1 */
    int i;

    for (i = 15; i > 0; i--) {
        block[i] = (uint8_t)((block[i] >> 1) | (uint8_t)(block[i - 1] << 7));
    }
    block[0] = (uint8_t)(block[0] >> 1);
    block[0] = (uint8_t)(block[0] ^ (uint8_t)(0xe1u & mask));
}

/* z = z * h, GCM bit order.  Bit-serial from the top bit of z: this is the
 * textbook definition and is constant time in the value of z and h (the loop
 * count depends only on 128). */
void aead_ghash_mul_soft(uint8_t z[16], const uint8_t h[16])
{
    uint8_t v[16];
    uint8_t acc[16];
    unsigned i;
    unsigned j;

    for (i = 0u; i < 16u; i++) {
        v[i] = h[i];
        acc[i] = 0u;
    }

    for (i = 0u; i < 128u; i++) {
        /* bit i of z, most significant bit of byte 0 first */
        uint32_t byte = (uint32_t)z[i >> 3];
        uint32_t bit = (byte >> (7u - (i & 7u))) & 1u;
        uint32_t mask = 0u - bit;

        for (j = 0u; j < 16u; j++) {
            acc[j] = (uint8_t)(acc[j] ^ (uint8_t)(v[j] & mask));
        }
        aead_ghash_mulx_soft(v);
    }

    for (i = 0u; i < 16u; i++) {
        z[i] = acc[i];
    }
}

/* One 16-byte block: acc = (acc ^ block) * h. */
static void aead_ghash_block(uint8_t acc[16], const uint8_t h[16],
                             const uint8_t block[16])
{
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        acc[i] = (uint8_t)(acc[i] ^ block[i]);
    }
    aead_ghash_mul_soft(acc, h);
}

void aead_ghash_soft(uint8_t acc[16], const uint8_t *h, const uint8_t *data,
                     size_t len)
{
    size_t off = 0u;

    while (off + 16u <= len) {
        aead_ghash_block(acc, h, data + off);
        off += 16u;
    }
    if (off < len) {
        uint8_t last[16];
        size_t i;
        size_t n = len - off;

        for (i = 0u; i < 16u; i++) {
            last[i] = 0u;
        }
        for (i = 0u; i < n; i++) {
            last[i] = data[off + i];
        }
        aead_ghash_block(acc, h, last);
    }
}

/* ------------------------------------------------------------------ */
/* POLYVAL: non-reflected bit order                                    */
/* ------------------------------------------------------------------ */

/*
 * RFC 8452 defines POLYVAL through GHASH rather than by an independent bit
 * loop:
 *
 *   POLYVAL(H, X_1, ..., X_n) =
 *       ByteReverse(GHASH(mulX_GHASH(ByteReverse(H)),
 *                         ByteReverse(X_1), ..., ByteReverse(X_n)))
 *
 * Implementing it exactly that way (rather than reusing the GHASH loop with a
 * different reduction constant) is what makes the two conventions impossible to
 * confuse: there is one multiplication routine, and POLYVAL is a byte-reversal
 * and a mulX away from it.
 */
static void aead_reverse16(uint8_t out[16], const uint8_t in[16])
{
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        out[i] = in[15u - i];
    }
}

/*
 * mulX_POLYVAL multiplies the field element by x.  POLYVAL reads the 16 bytes
 * little-endian (bit 0 of byte 0 is the coefficient of x^0), so this is a
 * left shift across the byte string with the reduction constant x^128 =
 * x^127 + x^126 + x^121 + 1 folded in at the top: byte 0 gets bit 0 and byte
 * 15 gets 0xc2 (bits 121, 126 and 127).
 *
 * NOTE: RFC 8452 Appendix A prints the worked value of mulX_POLYVAL for
 * 9c98c04d... as "...a5f2"; that is a typo, confirmed by verified erratum
 * 5854.  The correct last byte is 0x72.  The code below matches the errata and
 * the definition, not the printed typo.
 */
void aead_polyval_mulx_soft(uint8_t block[16])
{
    uint32_t msb = (uint32_t)(block[15] >> 7);
    uint32_t mask = 0u - msb;
    int i;

    for (i = 15; i > 0; i--) {
        block[i] = (uint8_t)((block[i] << 1) | (uint8_t)(block[i - 1] >> 7));
    }
    block[0] = (uint8_t)(block[0] << 1);
    block[0] = (uint8_t)(block[0] ^ (uint8_t)(0x01u & mask));
    block[15] = (uint8_t)(block[15] ^ (uint8_t)(0xc2u & mask));
}

/*
 * dot(x, h) = x * h * x^-128, which is what POLYVAL's iteration step uses.
 * It is computed through the RFC's own relation to GHASH, so there is exactly
 * one field multiplier in this file and the byte-order conversion cannot be
 * forgotten.
 */
void aead_polyval_mul_soft(uint8_t z[16], const uint8_t h[16])
{
    uint8_t rz[16];
    uint8_t rh[16];
    uint8_t acc[16];

    aead_reverse16(rz, z);
    aead_reverse16(rh, h);
    aead_ghash_mulx_soft(rh);        /* mulX_GHASH(ByteReverse(H)) */

    aead_ghash_mul_soft(rz, rh);     /* GHASH product */
    aead_reverse16(acc, rz);
    memcpy(z, acc, 16u);

    aead_secure_zero(rz, sizeof(rz));
    aead_secure_zero(rh, sizeof(rh));
    aead_secure_zero(acc, sizeof(acc));
}
