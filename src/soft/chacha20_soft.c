/*
 * chacha20_soft.c -- portable ChaCha20 (RFC 8439) and HChaCha20.
 *
 * The quarter-round is the only primitive here.  Three nonce layouts are
 * supported by the public API; this file provides the two block functions they
 * need plus a one-shot XOR for the IETF layout, so the stream context in the
 * mode layer stays a thin bookkeeping wrapper.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>

#define AEAD_CHACHA_ROUNDS 20u

static uint32_t aead_rotl32(uint32_t x, unsigned n)
{
    return (x << n) | (x >> (32u - n));
}

/* RFC 8439 section 2.1. */
static void aead_quarter_round(uint32_t *a, uint32_t *b, uint32_t *c,
                               uint32_t *d)
{
    *a += *b; *d ^= *a; *d = aead_rotl32(*d, 16u);
    *c += *d; *b ^= *c; *b = aead_rotl32(*b, 12u);
    *a += *b; *d ^= *a; *d = aead_rotl32(*d, 8u);
    *c += *d; *b ^= *c; *b = aead_rotl32(*b, 7u);
}

static void aead_chacha_permute(uint32_t st[16])
{
    unsigned i;

    for (i = 0u; i < AEAD_CHACHA_ROUNDS / 2u; i++) {
        /* Column rounds. */
        aead_quarter_round(&st[0], &st[4], &st[8],  &st[12]);
        aead_quarter_round(&st[1], &st[5], &st[9],  &st[13]);
        aead_quarter_round(&st[2], &st[6], &st[10], &st[14]);
        aead_quarter_round(&st[3], &st[7], &st[11], &st[15]);
        /* Diagonal rounds. */
        aead_quarter_round(&st[0], &st[5], &st[10], &st[15]);
        aead_quarter_round(&st[1], &st[6], &st[11], &st[12]);
        aead_quarter_round(&st[2], &st[7], &st[8],  &st[13]);
        aead_quarter_round(&st[3], &st[4], &st[9],  &st[14]);
    }
}

static void aead_chacha_serialize(uint8_t out[64], const uint32_t in[16],
                                  const uint32_t init[16])
{
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        aead_store_le32(out + 4u * i, in[i] + init[i]);
    }
}

static void aead_chacha_load_key(uint32_t st[16], const uint8_t key[32])
{
    unsigned i;

    for (i = 0u; i < 8u; i++) {
        st[4u + i] = aead_load_le32(key + 4u * i);
    }
}

void aead_chacha20_block_ietf(uint8_t out[64], const uint8_t key[32],
                              const uint8_t nonce[12], uint32_t counter)
{
    uint32_t init[16];
    uint32_t work[16];
    unsigned i;

    init[0] = 0x61707865u;
    init[1] = 0x3320646eu;
    init[2] = 0x79622d32u;
    init[3] = 0x6b206574u;
    aead_chacha_load_key(init, key);
    init[12] = counter;
    init[13] = aead_load_le32(nonce + 0u);
    init[14] = aead_load_le32(nonce + 4u);
    init[15] = aead_load_le32(nonce + 8u);

    for (i = 0u; i < 16u; i++) {
        work[i] = init[i];
    }
    aead_chacha_permute(work);
    aead_chacha_serialize(out, work, init);

    aead_secure_zero(init, sizeof(init));
    aead_secure_zero(work, sizeof(work));
}

void aead_chacha20_block_djb(uint8_t out[64], const uint8_t key[32],
                             const uint8_t nonce[8], uint64_t counter)
{
    uint32_t init[16];
    uint32_t work[16];
    unsigned i;

    init[0] = 0x61707865u;
    init[1] = 0x3320646eu;
    init[2] = 0x79622d32u;
    init[3] = 0x6b206574u;
    aead_chacha_load_key(init, key);
    init[12] = (uint32_t)(counter & 0xffffffffu);
    init[13] = (uint32_t)(counter >> 32);
    init[14] = aead_load_le32(nonce + 0u);
    init[15] = aead_load_le32(nonce + 4u);

    for (i = 0u; i < 16u; i++) {
        work[i] = init[i];
    }
    aead_chacha_permute(work);
    aead_chacha_serialize(out, work, init);

    aead_secure_zero(init, sizeof(init));
    aead_secure_zero(work, sizeof(work));
}

void aead_hchacha20_core(uint8_t subkey[32], const uint8_t key[32],
                         const uint8_t nonce16[16])
{
    uint32_t st[16];
    unsigned i;

    st[0] = 0x61707865u;
    st[1] = 0x3320646eu;
    st[2] = 0x79622d32u;
    st[3] = 0x6b206574u;
    aead_chacha_load_key(st, key);
    for (i = 0u; i < 4u; i++) {
        st[12u + i] = aead_load_le32(nonce16 + 4u * i);
    }

    /* HChaCha20 runs the permutation but never adds the input back. */
    aead_chacha_permute(st);

    /* The subkey is words 0..3 and 12..15. */
    for (i = 0u; i < 4u; i++) {
        aead_store_le32(subkey + 4u * i, st[i]);
        aead_store_le32(subkey + 16u + 4u * i, st[12u + i]);
    }
    aead_secure_zero(st, sizeof(st));
}

void aead_chacha20_xor(uint8_t *out, const uint8_t *in, size_t len,
                       const uint8_t key[32], const uint8_t nonce[12],
                       uint32_t counter)
{
    uint8_t block[64];
    size_t off = 0u;

    while (off < len) {
        size_t n = len - off;
        size_t i;

        if (n > 64u) {
            n = 64u;
        }
        aead_chacha20_block_ietf(block, key, nonce, counter);
        for (i = 0u; i < n; i++) {
            out[off + i] = (uint8_t)(in[off + i] ^ block[i]);
        }
        counter++;
        off += n;
    }
    aead_secure_zero(block, sizeof(block));
}
