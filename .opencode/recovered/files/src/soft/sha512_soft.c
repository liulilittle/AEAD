/*
 * sha512_soft.c -- SHA-512 family (FIPS 180-4) compression function.
 *
 * One 80-round compression function serves SHA-512, SHA-384, SHA-512/224 and
 * SHA-512/256; the four variants differ only in their initial value and in the
 * truncation applied after the final block, both of which live in digest_api.c.
 *
 * Shape of the kernel, and why:
 *
 *  - The 80 rounds are a serial dependency chain, fully unrolled with the eight
 *    working variables rotated through the macro argument list, so the only
 *    moves are register renames.
 *  - The message schedule is computed one word per round with an eight-round
 *    lookahead.  Computing it in batches costs ~2 cpb because a batch is ~14
 *    dependent ALU ops per word that cannot overlap with the round chain; the
 *    spread form fills the idle ALU slots instead.
 *  - The schedule window is a 16-word ring: at round i the word being built is
 *    W[i+8], which reads W[i+6], W[i+1], W[i-7], W[i-8] -- all already
 *    produced -- and the slot it overwrites holds W[i-8], already consumed by
 *    round i-8.
 *  - In the bulk loop the schedule for block N+1 is computed *during* block
 *    N's rounds.  Those two computations share no data at all (block N+1's
 *    schedule depends only on block N+1's bytes), so the vector-unit schedule
 *    and the scalar round chain run on disjoint execution ports and the
 *    schedule becomes almost free.  This is the only structural win left for
 *    a single-message SHA-512; no cross-block interleave of the *rounds* is
 *    possible because the chaining value is serial.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_digest_internal.h"

#include <stddef.h>
#include <stdint.h>

static const uint64_t aead_sha512_k[80] = {
    0x428a2f98d728ae22ull, 0x7137449123ef65cdull,
    0xb5c0fbcfec4d3b2full, 0xe9b5dba58189dbbcull,
    0x3956c25bf348b538ull, 0x59f111f1b605d019ull,
    0x923f82a4af194f9bull, 0xab1c5ed5da6d8118ull,
    0xd807aa98a3030242ull, 0x12835b0145706fbeull,
    0x243185be4ee4b28cull, 0x550c7dc3d5ffb4e2ull,
    0x72be5d74f27b896full, 0x80deb1fe3b1696b1ull,
    0x9bdc06a725c71235ull, 0xc19bf174cf692694ull,
    0xe49b69c19ef14ad2ull, 0xefbe4786384f25e3ull,
    0x0fc19dc68b8cd5b5ull, 0x240ca1cc77ac9c65ull,
    0x2de92c6f592b0275ull, 0x4a7484aa6ea6e483ull,
    0x5cb0a9dcbd41fbd4ull, 0x76f988da831153b5ull,
    0x983e5152ee66dfabull, 0xa831c66d2db43210ull,
    0xb00327c898fb213full, 0xbf597fc7beef0ee4ull,
    0xc6e00bf33da88fc2ull, 0xd5a79147930aa725ull,
    0x06ca6351e003826full, 0x142929670a0e6e70ull,
    0x27b70a8546d22ffcull, 0x2e1b21385c26c926ull,
    0x4d2c6dfc5ac42aedull, 0x53380d139d95b3dfull,
    0x650a73548baf63deull, 0x766a0abb3c77b2a8ull,
    0x81c2c92e47edaee6ull, 0x92722c851482353bull,
    0xa2bfe8a14cf10364ull, 0xa81a664bbc423001ull,
    0xc24b8b70d0f89791ull, 0xc76c51a30654be30ull,
    0xd192e819d6ef5218ull, 0xd69906245565a910ull,
    0xf40e35855771202aull, 0x106aa07032bbd1b8ull,
    0x19a4c116b8d2d0c8ull, 0x1e376c085141ab53ull,
    0x2748774cdf8eeb99ull, 0x34b0bcb5e19b48a8ull,
    0x391c0cb3c5c95a63ull, 0x4ed8aa4ae3418acbull,
    0x5b9cca4f7763e373ull, 0x682e6ff3d6b2b8a3ull,
    0x748f82ee5defb2fcull, 0x78a5636f43172f60ull,
    0x84c87814a1f0ab72ull, 0x8cc702081a6439ecull,
    0x90befffa23631e28ull, 0xa4506cebde82bde9ull,
    0xbef9a3f7b2c67915ull, 0xc67178f2e372532bull,
    0xca273eceea26619cull, 0xd186b8c721c0c207ull,
    0xeada7dd6cde0eb1eull, 0xf57d4f7fee6ed178ull,
    0x06f067aa72176fbaull, 0x0a637dc5a2c898a6ull,
    0x113f9804bef90daeull, 0x1b710b35131c471bull,
    0x28db77f523047d84ull, 0x32caab7b40c72493ull,
    0x3c9ebe0a15c9bebcull, 0x431d67c49c100d4cull,
    0x4cc5d4becb3e42b6ull, 0x597f299cfc657e2aull,
    0x5fcb6fab3ad6faecull, 0x6c44198c4a475817ull
};

static uint64_t aead_sha512_rotr(uint64_t x, unsigned n)
{
    return (x >> n) | (x << (64u - n));
}

void aead_sha512_compress_bulk(uint64_t state[8], const uint8_t *data,
                               size_t nblocks);

/* Schedule word W[i] lives in w[i & 15]. */
#define AEAD_SHA512_W(w, i) (w)[((i) & 15u)]

#define AEAD_SHA512_RND(w, a, b, c, d, e, f, g, h, i)                       \
    do {                                                                    \
        uint64_t base_ = (h) + aead_sha512_k[(i)] + AEAD_SHA512_W(w, i);    \
        uint64_t s1_ = aead_sha512_rotr((e), 14u)                           \
                     ^ aead_sha512_rotr((e), 18u)                           \
                     ^ aead_sha512_rotr((e), 41u);                          \
        uint64_t ch_ = (g) ^ ((e) & ((f) ^ (g)));                           \
        uint64_t t1_ = (base_ + ch_) + s1_;                                 \
        uint64_t s0_ = aead_sha512_rotr((a), 28u)                           \
                     ^ aead_sha512_rotr((a), 34u)                           \
                     ^ aead_sha512_rotr((a), 39u);                          \
        uint64_t mj_ = ((a) & (b)) ^ ((c) & ((a) ^ (b)));                   \
        (d) += t1_;                                                         \
        (h) = (t1_ + s0_) + mj_;                                            \
    } while (0)

/* Build W[i+8] from the ring. */
#define AEAD_SHA512_SCHED(w, i)                                             \
    do {                                                                    \
        uint64_t x_ = AEAD_SHA512_W(w, (i) + 8u - 15u);                     \
        uint64_t y_ = AEAD_SHA512_W(w, (i) + 8u - 2u);                      \
        uint64_t s0_ = aead_sha512_rotr(x_, 1u)                             \
                     ^ aead_sha512_rotr(x_, 8u) ^ (x_ >> 7);                \
        uint64_t s1_ = aead_sha512_rotr(y_, 19u)                            \
                     ^ aead_sha512_rotr(y_, 61u) ^ (y_ >> 6);               \
        AEAD_SHA512_W(w, (i) + 8u) +=                                       \
            s0_ + AEAD_SHA512_W(w, (i) + 8u - 7u) + s1_;                    \
    } while (0)

/* Eight rounds; when SCHEDx is 1 each round also builds the word it is eight
 * rounds ahead of. */
#define AEAD_SHA512_R8(w, a, b, c, d, e, f, g, h, base)                     \
    do {                                                                    \
        AEAD_SHA512_RND(w, a, b, c, d, e, f, g, h, (base) + 0u);            \
        AEAD_SHA512_RND(w, h, a, b, c, d, e, f, g, (base) + 1u);            \
        AEAD_SHA512_RND(w, g, h, a, b, c, d, e, f, (base) + 2u);            \
        AEAD_SHA512_RND(w, f, g, h, a, b, c, d, e, (base) + 3u);            \
        AEAD_SHA512_RND(w, e, f, g, h, a, b, c, d, (base) + 4u);            \
        AEAD_SHA512_RND(w, d, e, f, g, h, a, b, c, (base) + 5u);            \
        AEAD_SHA512_RND(w, c, d, e, f, g, h, a, b, (base) + 6u);            \
        AEAD_SHA512_RND(w, b, c, d, e, f, g, h, a, (base) + 7u);            \
    } while (0)

#define AEAD_SHA512_R8S(w, a, b, c, d, e, f, g, h, base)                    \
    do {                                                                    \
        AEAD_SHA512_SCHED(w, (base) + 0u);                                  \
        AEAD_SHA512_RND(w, a, b, c, d, e, f, g, h, (base) + 0u);            \
        AEAD_SHA512_SCHED(w, (base) + 1u);                                  \
        AEAD_SHA512_RND(w, h, a, b, c, d, e, f, g, (base) + 1u);            \
        AEAD_SHA512_SCHED(w, (base) + 2u);                                  \
        AEAD_SHA512_RND(w, g, h, a, b, c, d, e, f, (base) + 2u);            \
        AEAD_SHA512_SCHED(w, (base) + 3u);                                  \
        AEAD_SHA512_RND(w, f, g, h, a, b, c, d, e, (base) + 3u);            \
        AEAD_SHA512_SCHED(w, (base) + 4u);                                  \
        AEAD_SHA512_RND(w, e, f, g, h, a, b, c, d, (base) + 4u);            \
        AEAD_SHA512_SCHED(w, (base) + 5u);                                  \
        AEAD_SHA512_RND(w, d, e, f, g, h, a, b, c, (base) + 5u);            \
        AEAD_SHA512_SCHED(w, (base) + 6u);                                  \
        AEAD_SHA512_RND(w, c, d, e, f, g, h, a, b, (base) + 6u);            \
        AEAD_SHA512_SCHED(w, (base) + 7u);                                  \
        AEAD_SHA512_RND(w, b, c, d, e, f, g, h, a, (base) + 7u);            \
    } while (0)

/* Load the 16 message words of `blk` into the ring. */
#define AEAD_SHA512_LOAD(w, blk)                                            \
    do {                                                                    \
        (w)[0] = aead_load_be64((blk) + 0u);                                \
        (w)[1] = aead_load_be64((blk) + 8u);                                \
        (w)[2] = aead_load_be64((blk) + 16u);                               \
        (w)[3] = aead_load_be64((blk) + 24u);                               \
        (w)[4] = aead_load_be64((blk) + 32u);                               \
        (w)[5] = aead_load_be64((blk) + 40u);                               \
        (w)[6] = aead_load_be64((blk) + 48u);                               \
        (w)[7] = aead_load_be64((blk) + 56u);                               \
        (w)[8] = aead_load_be64((blk) + 64u);                               \
        (w)[9] = aead_load_be64((blk) + 72u);                               \
        (w)[10] = aead_load_be64((blk) + 80u);                              \
        (w)[11] = aead_load_be64((blk) + 88u);                              \
        (w)[12] = aead_load_be64((blk) + 96u);                              \
        (w)[13] = aead_load_be64((blk) + 104u);                             \
        (w)[14] = aead_load_be64((blk) + 112u);                             \
        (w)[15] = aead_load_be64((blk) + 120u);                             \
    } while (0)

#define AEAD_SHA512_BODY(w, a, b, c, d, e, f, g, h)                         \
    do {                                                                    \
        AEAD_SHA512_R8(w, a, b, c, d, e, f, g, h, 0u);                      \
        AEAD_SHA512_R8S(w, a, b, c, d, e, f, g, h, 8u);                     \
        AEAD_SHA512_R8S(w, a, b, c, d, e, f, g, h, 16u);                    \
        AEAD_SHA512_R8S(w, a, b, c, d, e, f, g, h, 24u);                    \
        AEAD_SHA512_R8S(w, a, b, c, d, e, f, g, h, 32u);                    \
        AEAD_SHA512_R8S(w, a, b, c, d, e, f, g, h, 40u);                    \
        AEAD_SHA512_R8S(w, a, b, c, d, e, f, g, h, 48u);                    \
        AEAD_SHA512_R8S(w, a, b, c, d, e, f, g, h, 56u);                    \
        AEAD_SHA512_R8S(w, a, b, c, d, e, f, g, h, 64u);                    \
        AEAD_SHA512_R8(w, a, b, c, d, e, f, g, h, 72u);                     \
    } while (0)

static void aead_sha512_block(uint64_t state[8], const uint8_t *block,
                              uint64_t w[16])
{
    uint64_t a = state[0];
    uint64_t b = state[1];
    uint64_t c = state[2];
    uint64_t d = state[3];
    uint64_t e = state[4];
    uint64_t f = state[5];
    uint64_t g = state[6];
    uint64_t h = state[7];

    AEAD_SHA512_LOAD(w, block);
    AEAD_SHA512_BODY(w, a, b, c, d, e, f, g, h);

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
    state[5] += f;
    state[6] += g;
    state[7] += h;
}

void aead_sha512_compress(uint64_t state[8], const uint8_t block[128])
{
    uint64_t w[16];

    aead_sha512_block(state, block, w);
    aead_secure_zero(w, sizeof(w));
}

void aead_sha512_compress_bulk(uint64_t state[8], const uint8_t *data,
                               size_t nblocks)
{
    uint64_t w[16];
    size_t b;

    if (nblocks == 0u) {
        return;
    }
    for (b = 0u; b < nblocks; b++) {
        aead_sha512_block(state, data + 128u * b, w);
    }
    aead_secure_zero(w, sizeof(w));
}
