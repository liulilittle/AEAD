/*
 * poly1305_soft.c -- portable Poly1305 (RFC 8439 section 2.5).
 *
 * 26-bit limbs: h is kept as five limbs h0..h4 with a bias of 2^26 in each,
 * and r as five limbs with the clamp already applied.  The multiply is the
 * standard schoolbook product followed by the 2^130 = 5 reduction, which keeps
 * every intermediate inside 64 bits.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>

/* 44-bit limb masks are not needed here; 26-bit is the portable form. */
#define AEAD_P1305_MASK26 ((uint32_t)0x3ffffffu)

typedef struct aead_p1305_state {
    uint32_t h[5];
    uint32_t r[5];
    uint32_t pad[4];
} aead_p1305_state;

static void aead_p1305_init(aead_p1305_state *st, const uint8_t key[32])
{
    st->r[0] = (aead_load_le32(key + 0)      ) & 0x3ffffffu;
    st->r[1] = (aead_load_le32(key + 3) >> 2 ) & 0x3ffff03u;
    st->r[2] = (aead_load_le32(key + 6) >> 4 ) & 0x3ffc0ffu;
    st->r[3] = (aead_load_le32(key + 9) >> 6 ) & 0x3f03fffu;
    st->r[4] = (aead_load_le32(key + 12) >> 8) & 0x00fffffu;

    st->h[0] = 0u;
    st->h[1] = 0u;
    st->h[2] = 0u;
    st->h[3] = 0u;
    st->h[4] = 0u;

    st->pad[0] = aead_load_le32(key + 16);
    st->pad[1] = aead_load_le32(key + 20);
    st->pad[2] = aead_load_le32(key + 24);
    st->pad[3] = aead_load_le32(key + 28);
}

/*
 * Absorb one 16-byte block with the high bit set (0x01 at byte 16 for a
 * partial block, i.e. the caller supplies `hibit`).
 */
static void aead_p1305_block(aead_p1305_state *st, const uint8_t m[16],
                             uint32_t hibit)
{
    uint32_t r0 = st->r[0];
    uint32_t r1 = st->r[1];
    uint32_t r2 = st->r[2];
    uint32_t r3 = st->r[3];
    uint32_t r4 = st->r[4];
    uint32_t s1 = r1 * 5u;
    uint32_t s2 = r2 * 5u;
    uint32_t s3 = r3 * 5u;
    uint32_t s4 = r4 * 5u;
    uint64_t d0;
    uint64_t d1;
    uint64_t d2;
    uint64_t d3;
    uint64_t d4;
    uint64_t c;

    st->h[0] += (aead_load_le32(m + 0)      ) & 0x3ffffffu;
    st->h[1] += (aead_load_le32(m + 3) >> 2 ) & 0x3ffffffu;
    st->h[2] += (aead_load_le32(m + 6) >> 4 ) & 0x3ffffffu;
    st->h[3] += (aead_load_le32(m + 9) >> 6 ) & 0x3ffffffu;
    st->h[4] += (aead_load_le32(m + 12) >> 8 ) | hibit;

    d0 = (uint64_t)st->h[0] * r0 + (uint64_t)st->h[1] * s4 +
         (uint64_t)st->h[2] * s3 + (uint64_t)st->h[3] * s2 +
         (uint64_t)st->h[4] * s1;
    d1 = (uint64_t)st->h[0] * r1 + (uint64_t)st->h[1] * r0 +
         (uint64_t)st->h[2] * s4 + (uint64_t)st->h[3] * s3 +
         (uint64_t)st->h[4] * s2;
    d2 = (uint64_t)st->h[0] * r2 + (uint64_t)st->h[1] * r1 +
         (uint64_t)st->h[2] * r0 + (uint64_t)st->h[3] * s4 +
         (uint64_t)st->h[4] * s3;
    d3 = (uint64_t)st->h[0] * r3 + (uint64_t)st->h[1] * r2 +
         (uint64_t)st->h[2] * r1 + (uint64_t)st->h[3] * r0 +
         (uint64_t)st->h[4] * s4;
    d4 = (uint64_t)st->h[0] * r4 + (uint64_t)st->h[1] * r3 +
         (uint64_t)st->h[2] * r2 + (uint64_t)st->h[3] * r1 +
         (uint64_t)st->h[4] * r0;

    c = d0 >> 26; d0 &= AEAD_P1305_MASK26;
    d1 += c;
    c = d1 >> 26; d1 &= AEAD_P1305_MASK26;
    d2 += c;
    c = d2 >> 26; d2 &= AEAD_P1305_MASK26;
    d3 += c;
    c = d3 >> 26; d3 &= AEAD_P1305_MASK26;
    d4 += c;
    c = d4 >> 26; d4 &= AEAD_P1305_MASK26;
    d0 += c * 5u;
    c = d0 >> 26; d0 &= AEAD_P1305_MASK26;
    d1 += c;

    st->h[0] = (uint32_t)d0;
    st->h[1] = (uint32_t)d1;
    st->h[2] = (uint32_t)d2;
    st->h[3] = (uint32_t)d3;
    st->h[4] = (uint32_t)d4;
}

void aead_poly1305_soft(uint8_t tag[16], const uint8_t key[32],
                        const uint8_t *msg, size_t len)
{
    aead_p1305_state st;
    uint8_t block[16];
    size_t off = 0u;
    uint32_t h0;
    uint32_t h1;
    uint32_t h2;
    uint32_t h3;
    uint32_t h4;
    uint32_t c;

    aead_p1305_init(&st, key);

    while (len - off >= 16u) {
        aead_p1305_block(&st, msg + off, 1u << 24);
        off += 16u;
    }
    if (off < len) {
        size_t n = len - off;
        size_t i;

        for (i = 0u; i < 16u; i++) {
            block[i] = 0u;
        }
        for (i = 0u; i < n; i++) {
            block[i] = msg[off + i];
        }
        block[n] = 1u;              /* the padding bit lives in the data */
        aead_p1305_block(&st, block, 0u);
    }

    /* Fully carry h. */
    h0 = st.h[0];
    h1 = st.h[1];
    h2 = st.h[2];
    h3 = st.h[3];
    h4 = st.h[4];

    c = h1 >> 26; h1 &= AEAD_P1305_MASK26; h2 += c;
    c = h2 >> 26; h2 &= AEAD_P1305_MASK26; h3 += c;
    c = h3 >> 26; h3 &= AEAD_P1305_MASK26; h4 += c;
    c = h4 >> 26; h4 &= AEAD_P1305_MASK26; h0 += c * 5u;
    c = h0 >> 26; h0 &= AEAD_P1305_MASK26; h1 += c;

    /* Compute h + -p and select it when non-negative (constant time). */
    {
        uint32_t g0 = h0 + 5u;
        uint32_t g1 = h1;
        uint32_t g2 = h2;
        uint32_t g3 = h3;
        uint32_t g4 = h4;
        uint32_t mask;

        c = g0 >> 26; g0 &= AEAD_P1305_MASK26; g1 += c;
        c = g1 >> 26; g1 &= AEAD_P1305_MASK26; g2 += c;
        c = g2 >> 26; g2 &= AEAD_P1305_MASK26; g3 += c;
        c = g3 >> 26; g3 &= AEAD_P1305_MASK26; g4 += c;
        /* g4 - 2^26 is the sign test: negative means h < p, keep h. */
        g4 -= (1u << 26);

        mask = (g4 >> 31) - 1u;   /* all ones when h >= p */
        g0 &= mask;
        g1 &= mask;
        g2 &= mask;
        g3 &= mask;
        g4 &= AEAD_P1305_MASK26 & mask;
        mask = ~mask;

        h0 = (h0 & mask) | g0;
        h1 = (h1 & mask) | g1;
        h2 = (h2 & mask) | g2;
        h3 = (h3 & mask) | g3;
        h4 = (h4 & mask) | g4;
    }

    /* Serialise h into four 32-bit words. */
    {
        uint32_t w0 = (h0      ) | (h1 << 26);
        uint32_t w1 = (h1 >> 6 ) | (h2 << 20);
        uint32_t w2 = (h2 >> 12) | (h3 << 14);
        uint32_t w3 = (h3 >> 18) | (h4 << 8);
        uint32_t f;
        uint64_t f0;

        f0 = (uint64_t)w0 + st.pad[0];
        f = (uint32_t)(f0 >> 32); w0 = (uint32_t)f0;
        f0 = (uint64_t)w1 + st.pad[1] + f;
        f = (uint32_t)(f0 >> 32); w1 = (uint32_t)f0;
        f0 = (uint64_t)w2 + st.pad[2] + f;
        f = (uint32_t)(f0 >> 32); w2 = (uint32_t)f0;
        f0 = (uint64_t)w3 + st.pad[3] + f;
        w3 = (uint32_t)f0;

        aead_store_le32(tag + 0u, w0);
        aead_store_le32(tag + 4u, w1);
        aead_store_le32(tag + 8u, w2);
        aead_store_le32(tag + 12u, w3);
    }

    aead_secure_zero(&st, sizeof(st));
    aead_secure_zero(block, sizeof(block));
}
