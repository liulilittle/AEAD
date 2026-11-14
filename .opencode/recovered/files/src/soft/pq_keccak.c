/*
 * pq_keccak.c -- Keccak-f[1600] and the four SHA-3/SHAKE functions ML-KEM
 * needs (SHA3-256, SHA3-512, SHAKE128, SHAKE256).
 *
 * This file is deliberately independent of sha256_soft.c and uses the pq_
 * prefix so that the ML-KEM work does not collide with the separate SHA-3
 * implementation.  When that implementation lands, the two should be merged
 * and this copy retired; the exported internal names are aead_pq_*.
 *
 * aead_pq_keccakf1600() is the tier dispatcher.  "auto" runs the BMI1 kernel
 * (src/x86/sha3_bmi.c -- the same permutation the SHA-3 digest tier selects)
 * on an x86-64 CPU that has BMI1, because it measured 1.17x faster than the
 * portable permutation (577 vs 674 cycles, Zen 4, .opencode/tmp/keccak_tiers.c).
 * An explicit AEAD_PQ_BACKEND=avx2 (x86-64) or =neon (AArch64) pin reaches
 * src/x86/pq_keccakf1600_avx2.c / src/arm/pq_keccakf1600_neon.c, which the
 * differential test and the benchmark drive; they stay out of "auto" because
 * they measured slower than the portable permutation (SP86).  Everything else
 * runs the portable permutation below.
 *
 * The sponge absorbs and squeezes whole little-endian lanes when the
 * position and the length allow it, and falls back to the byte loop for
 * unaligned prefixes, sub-word tails and the block edge.  The state is still
 * a plain uint64_t array; only the lane accessors swap bytes on the
 * big-endian port (s390x), so the byte string stays exactly FIPS-202 order.
 *
 * Copyright waived (CC0-1.0).
 */

#include "../core/aead_soft_internal.h"
#include "../core/aead_pq_internal.h"

#if defined(AEAD_ARCH_X86_64)
#  include "../x86/aead_x86_digest_internal.h"
#endif

#include <stddef.h>
#include <stdint.h>
#include <string.h>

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

static void keccakf1600_soft(uint64_t a[25])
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

/*
 * Tier dispatch.  keccakf1600_soft() always exists, so AEAD_PQ_BACKEND=soft
 * keeps the reference permutation reachable for the differential test.
 *
 * This asks aead_pq_keccak_backend(), not aead_pq_backend(): the single-stream
 * vector kernels measured slower than this permutation (SP86: 2070 vs 757 TSC
 * cycles), so "auto" keeps keccak on soft and only an explicit
 * AEAD_PQ_BACKEND=avx2|neon pin reaches the vector kernel.  See pq_backend.c.
 */
void aead_pq_keccakf1600(uint64_t a[25])
{
#if defined(AEAD_ARCH_X86_64)
    if (aead_pq_keccak_backend() == AEAD_PQ_BACKEND_AVX2) {
        aead_pq_keccakf1600_avx2(a);
        return;
    }
#endif
/*
 * AArch64 only: CMake defines AEAD_ARCH_ARM64 for BOTH AArch64 and AArch32
 * (it means "the src/arm backend tree is present"), but
 * src/arm/pq_keccakf1600_neon.c has no kernel on AArch32 -- it has no 64-bit
 * lane variable shift, so Keccak's lane rotation cannot be expressed.  Without
 * the !ARM32 test an arm32 link fails with `undefined reference to
 * aead_pq_keccakf1600_neon` (found by the cross C0 leg, 2026-10-31).
 */
#if defined(AEAD_ARCH_ARM64) && !defined(AEAD_ARCH_ARM32)
    if (aead_pq_keccak_backend() == AEAD_PQ_BACKEND_NEON) {
        aead_pq_keccakf1600_neon(a);
        return;
    }
#endif
/*
 * BMI1 tier, auto-selected: the same permutation src/x86/sha3_bmi.c provides
 * to the SHA-3 digest path, where chi's `(~b[x+1]) & b[x+2]` becomes one ANDN.
 * It is a scalar kernel, so it does not have the register-pressure problem
 * that makes the vector versions slower (577 vs 674 cycles measured on Zen 4,
 * see aead_pq_internal.h).  Placed after the vector pins so an explicit
 * AEAD_PQ_BACKEND=avx2|neon still reaches those kernels, and gated inside
 * aead_pq_keccak_bmi() so AEAD_PQ_BACKEND=soft keeps the portable permutation.
 */
#if defined(AEAD_ARCH_X86_64)
    if (aead_pq_keccak_bmi() != 0) {
        aead_sha3_bmi_f1600(a);
        return;
    }
#endif
    keccakf1600_soft(a);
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

/* Little-endian lane access.  The sponge state is a byte string in the
 * little-endian order FIPS-202 defines, so a word copy must not inherit the
 * host byte order.  On the big-endian port this is the only byte swapping in
 * the sponge; the state itself stays a plain uint64_t array. */
static uint64_t pq_sponge_load_le64(const uint8_t *p)
{
    uint64_t v;

    memcpy(&v, p, sizeof(v));
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
    v = __builtin_bswap64(v);
#endif
    return v;
}

static void pq_sponge_store_le64(uint8_t *p, uint64_t v)
{
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
    v = __builtin_bswap64(v);
#endif
    memcpy(p, &v, sizeof(v));
}

void aead_pq_sponge_absorb(aead_pq_sponge *sp, const uint8_t *in, size_t len)
{
    size_t i = 0u;

    while (i < len) {
        if ((sp->pos & 7u) == 0u && i + 8u <= len
            && sp->pos + 8u <= sp->rate) {
            sp->state[sp->pos >> 3] ^= pq_sponge_load_le64(in + i);
            sp->pos += 8u;
            i += 8u;
        } else {
            unsigned shift = (unsigned)(sp->pos & 7u) * 8u;

            sp->state[sp->pos >> 3] ^= (uint64_t)in[i] << shift;
            sp->pos++;
            i++;
        }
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
    size_t i = 0u;

    while (i < len) {
        if (sp->pos == sp->rate) {
            aead_pq_keccakf1600(sp->state);
            sp->pos = 0u;
        }
        if ((sp->pos & 7u) == 0u && i + 8u <= len
            && sp->pos + 8u <= sp->rate) {
            pq_sponge_store_le64(out + i, sp->state[sp->pos >> 3]);
            sp->pos += 8u;
            i += 8u;
        } else {
            unsigned shift = (unsigned)(sp->pos & 7u) * 8u;

            out[i] = (uint8_t)(sp->state[sp->pos >> 3] >> shift);
            sp->pos++;
            i++;
        }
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
