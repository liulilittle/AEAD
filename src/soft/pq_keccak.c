/*
 * pq_keccak.c -- Keccak-f[1600] and the four SHA-3/SHAKE functions ML-KEM
 * needs (SHA3-256, SHA3-512, SHAKE128, SHAKE256).
 *
 * This file is deliberately independent of sha256_soft.c and uses the pq_
 * prefix so that the ML-KEM work does not collide with the separate SHA-3
 * implementation.  When that implementation lands, the two should be merged
 * and this copy retired; the exported internal names are aead_pq_*.
 *
 * The sponge works on bytes rather than on native words, so the big-endian
 * port (s390x) needs no byte-swapping: every lane is loaded and stored one
 * byte at a time in the little-endian order that Keccak defines.
 *
 * Copyright waived (CC0-1.0).
 */

#include "../core/aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Keccak-f[1600]                                                      */
/* ------------------------------------------------------------------ */

static uint64_t rotl64(uint64_t x, unsigned n)
{
    /* A rotate by 0 would shift by 64, which is undefined; rho[0] is 0. */
    if (n == 0u) {
        return x;
    }
    return (x << n) | (x >> (64u - n));
}

void aead_pq_keccakf1600(uint64_t a[25])
{
    static const uint64_t rc[24] = {
        UINT64_C(0x0000000000000001), UINT64_C(0x0000000000008082),
        UINT64_C(0x800000000000808a), UINT64_C(0x8000000080008000),
        UINT64_C(0x000000000000808b), UINT64_C(0x0000000080000001),
        UINT64_C(0x8000000080008081), UINT64_C(0x8000000000008009),
        UINT64_C(0x000000000000008a), UINT64_C(0x0000000000000088),
        UINT64_C(0x0000000080008009), UINT64_C(0x000000008000000a),
        UINT64_C(0x000000008000808b), UINT64_C(0x800000000000008b),
        UINT64_C(0x8000000000008089), UINT64_C(0x8000000000008003),
        UINT64_C(0x8000000000008002), UINT64_C(0x8000000000000080),
        UINT64_C(0x000000000000800a), UINT64_C(0x800000008000000a),
        UINT64_C(0x8000000080008081), UINT64_C(0x8000000000008080),
        UINT64_C(0x0000000080000001), UINT64_C(0x8000000080008008)
    };
    /* rho[x + 5y] */
    static const unsigned rho[25] = {
        0u, 1u, 62u, 28u, 27u,
        36u, 44u, 6u, 55u, 20u,
        3u, 10u, 43u, 25u, 39u,
        41u, 45u, 15u, 21u, 8u,
        18u, 2u, 61u, 56u, 14u
    };
    uint64_t b[25];
    uint64_t c[5];
    uint64_t d[5];
    unsigned round;
    unsigned x;
    unsigned y;

    for (round = 0u; round < 24u; round++) {
        for (x = 0u; x < 5u; x++) {
            c[x] = a[x] ^ a[x + 5u] ^ a[x + 10u] ^ a[x + 15u] ^
                   a[x + 20u];
        }
        for (x = 0u; x < 5u; x++) {
            d[x] = c[(x + 4u) % 5u] ^ rotl64(c[(x + 1u) % 5u], 1u);
        }
        for (y = 0u; y < 5u; y++) {
            for (x = 0u; x < 5u; x++) {
                a[x + 5u * y] ^= d[x];
            }
        }

        /* rho then pi: B[y][2x + 3y] = rot(A[x][y], rho[x][y]) */
        for (y = 0u; y < 5u; y++) {
            for (x = 0u; x < 5u; x++) {
                b[y + 5u * ((2u * x + 3u * y) % 5u)] =
                    rotl64(a[x + 5u * y], rho[x + 5u * y]);
            }
        }

        /* chi */
        for (y = 0u; y < 5u; y++) {
            for (x = 0u; x < 5u; x++) {
                a[x + 5u * y] = b[x + 5u * y] ^
                    ((~b[(x + 1u) % 5u + 5u * y]) &
                     b[(x + 2u) % 5u + 5u * y]);
            }
        }

        a[0] ^= rc[round];
    }
}

/* ------------------------------------------------------------------ */
/* Sponge                                                              */
/* ------------------------------------------------------------------ */

/* The struct lives in aead_soft_internal.h so that ML-KEM can keep a XOF
 * stream open while rejection-sampling an arbitrary number of blocks. */

void aead_pq_sponge_init(aead_pq_sponge *sp, size_t rate, uint8_t domain)
{
    unsigned i;

    for (i = 0u; i < 25u; i++) {
        sp->state[i] = 0u;
    }
    sp->rate = rate;
    sp->pos = 0u;
    sp->domain = domain;
}

void aead_pq_sponge_absorb(aead_pq_sponge *sp, const uint8_t *in, size_t len)
{
    size_t i;

    for (i = 0u; i < len; i++) {
        unsigned shift = (unsigned)(sp->pos & 7u) * 8u;

        sp->state[sp->pos >> 3] ^= (uint64_t)in[i] << shift;
        sp->pos++;
        if (sp->pos == sp->rate) {
            aead_pq_keccakf1600(sp->state);
            sp->pos = 0u;
        }
    }
}

void aead_pq_sponge_finalize(aead_pq_sponge *sp)
{
    unsigned shift = (unsigned)(sp->pos & 7u) * 8u;
    unsigned tail = (unsigned)((sp->rate - 1u) & 7u) * 8u;

    sp->state[sp->pos >> 3] ^= (uint64_t)sp->domain << shift;
    sp->state[(sp->rate - 1u) >> 3] ^= UINT64_C(0x80) << tail;
    aead_pq_keccakf1600(sp->state);
    sp->pos = 0u;
}

void aead_pq_sponge_squeeze(aead_pq_sponge *sp, uint8_t *out, size_t len)
{
    size_t i;

    for (i = 0u; i < len; i++) {
        unsigned shift;

        if (sp->pos == sp->rate) {
            aead_pq_keccakf1600(sp->state);
            sp->pos = 0u;
        }
        shift = (unsigned)(sp->pos & 7u) * 8u;
        out[i] = (uint8_t)(sp->state[sp->pos >> 3] >> shift);
        sp->pos++;
    }
}

void aead_pq_sponge_clear(aead_pq_sponge *sp)
{
    aead_secure_zero(sp, sizeof(*sp));
}

/* ------------------------------------------------------------------ */
/* One-shot hash functions                                             */
/* ------------------------------------------------------------------ */

void aead_pq_sha3_256(uint8_t out[32], const uint8_t *in, size_t len)
{
    aead_pq_sponge sp;

    aead_pq_sponge_init(&sp, 136u, 0x06u);
    aead_pq_sponge_absorb(&sp, in, len);
    aead_pq_sponge_finalize(&sp);
    aead_pq_sponge_squeeze(&sp, out, 32u);
    aead_pq_sponge_clear(&sp);
}

void aead_pq_sha3_512(uint8_t out[64], const uint8_t *in, size_t len)
{
    aead_pq_sponge sp;

    aead_pq_sponge_init(&sp, 72u, 0x06u);
    aead_pq_sponge_absorb(&sp, in, len);
    aead_pq_sponge_finalize(&sp);
    aead_pq_sponge_squeeze(&sp, out, 64u);
    aead_pq_sponge_clear(&sp);
}

void aead_pq_shake128(uint8_t *out, size_t out_len, const uint8_t *in,
                      size_t in_len)
{
    aead_pq_sponge sp;

    aead_pq_sponge_init(&sp, 168u, 0x1fu);
    aead_pq_sponge_absorb(&sp, in, in_len);
    aead_pq_sponge_finalize(&sp);
    aead_pq_sponge_squeeze(&sp, out, out_len);
    aead_pq_sponge_clear(&sp);
}

void aead_pq_shake256(uint8_t *out, size_t out_len, const uint8_t *in,
                      size_t in_len)
{
    aead_pq_sponge sp;

    aead_pq_sponge_init(&sp, 136u, 0x1fu);
    aead_pq_sponge_absorb(&sp, in, in_len);
    aead_pq_sponge_finalize(&sp);
    aead_pq_sponge_squeeze(&sp, out, out_len);
    aead_pq_sponge_clear(&sp);
}
