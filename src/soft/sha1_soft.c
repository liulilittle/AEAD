/*
 * sha1_soft.c -- SHA-1 (FIPS 180-4) compression function.
 *
 * SHA-1 is retained for legacy protocols only; see aead_digest_is_legacy().
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_digest_internal.h"

#include <stddef.h>
#include <stdint.h>

static uint32_t aead_sha1_rotl(uint32_t x, unsigned n)
{
    return (x << n) | (x >> (32u - n));
}

void aead_sha1_compress_bulk(uint32_t state[5], const uint8_t *data,
                             size_t nblocks);

static void aead_sha1_block(uint32_t state[5], const uint8_t block[64],
                            uint32_t w[80])
{
    uint32_t a = state[0];
    uint32_t b = state[1];
    uint32_t c = state[2];
    uint32_t d = state[3];
    uint32_t e = state[4];
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        w[i] = aead_load_be32(block + 4u * i);
    }
    for (i = 16u; i < 80u; i++) {
        w[i] = aead_sha1_rotl(w[i - 3u] ^ w[i - 8u] ^ w[i - 14u] ^ w[i - 16u],
                              1u);
    }

    for (i = 0u; i < 80u; i++) {
        uint32_t f;
        uint32_t k;
        uint32_t t;

        if (i < 20u) {
            f = (b & c) | (~b & d);
            k = 0x5a827999u;
        } else if (i < 40u) {
            f = b ^ c ^ d;
            k = 0x6ed9eba1u;
        } else if (i < 60u) {
            f = (b & c) | (b & d) | (c & d);
            k = 0x8f1bbcdcu;
        } else {
            f = b ^ c ^ d;
            k = 0xca62c1d6u;
        }

        t = aead_sha1_rotl(a, 5u) + f + e + k + w[i];
        e = d;
        d = c;
        c = aead_sha1_rotl(b, 30u);
        b = a;
        a = t;
    }

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
}

void aead_sha1_compress(uint32_t state[5], const uint8_t block[64])
{
    uint32_t w[80];

    aead_sha1_block(state, block, w);
    aead_secure_zero(w, sizeof(w));
}

void aead_sha1_compress_bulk(uint32_t state[5], const uint8_t *data,
                             size_t nblocks)
{
    uint32_t w[80];
    size_t b;

    for (b = 0u; b < nblocks; b++) {
        aead_sha1_block(state, data + 64u * b, w);
    }
    aead_secure_zero(w, sizeof(w));
}
