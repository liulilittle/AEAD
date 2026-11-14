/*
 * aead_ascon_internal.h -- the Ascon permutation, in one place.
 *
 * NIST SP 800-232 (final, August 2025) defines a single permutation family for
 * every Ascon variant; Ascon-AEAD128 and Ascon-Hash256 differ only in how they
 * drive it (initialisation, rate, round counts, padding, output).  A second
 * copy of the round function in the digest layer would be two implementations
 * of the same algorithm that could drift, so src/aead/aead_ascon.c and
 * src/soft/digest_api.c both include this header and the round function is
 * inlined into each translation unit.
 *
 * Round constants, section 3.2: c_i = const_(16-rnd+i) with Table 5's const
 * values, so p[12] uses 0xf0 0xe1 ... 0x4b from round 0, and p[8] uses the last
 * eight of those rounds (0xb4 ... 0x4b).  That is exactly what the reference
 * implementation's P8() applies, and what Ascon-AEAD128's "b = 8" parameter in
 * Table 13 means.
 *
 * The substitution layer is written in the reference implementation's 5-step
 * form; it computes the same function as section 3.3's boolean equations for
 * the 5-bit S-box.  The linear layer is Section 3.4's Sigma_0..Sigma_4 with
 * rotations 19/28, 61/39, 1/6, 10/17 and 7/41.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_ASCON_INTERNAL_H
#define AEAD_ASCON_INTERNAL_H

#include "aead_internal.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AEAD_ASCON_ROUNDS 12u

#define AEAD_ASCON_ROR(x, n) (((x) >> (n)) | ((x) << (64u - (n))))

/* One round of p: constant addition, S-box, linear diffusion. */
AEAD_INLINE void aead_ascon_round(uint64_t x[5], uint64_t c)
{
    uint64_t t0;
    uint64_t t1;
    uint64_t t2;
    uint64_t t3;
    uint64_t t4;

    x[2] ^= c;

    x[0] ^= x[4];
    x[4] ^= x[3];
    x[2] ^= x[1];

    t0 = x[0] ^ (~x[1] & x[2]);
    t1 = x[1] ^ (~x[2] & x[3]);
    t2 = x[2] ^ (~x[3] & x[4]);
    t3 = x[3] ^ (~x[4] & x[0]);
    t4 = x[4] ^ (~x[0] & x[1]);

    t1 ^= t0;
    t0 ^= t4;
    t3 ^= t2;
    t2 = ~t2;

    x[0] = t0 ^ AEAD_ASCON_ROR(t0, 19) ^ AEAD_ASCON_ROR(t0, 28);
    x[1] = t1 ^ AEAD_ASCON_ROR(t1, 61) ^ AEAD_ASCON_ROR(t1, 39);
    x[2] = t2 ^ AEAD_ASCON_ROR(t2, 1) ^ AEAD_ASCON_ROR(t2, 6);
    x[3] = t3 ^ AEAD_ASCON_ROR(t3, 10) ^ AEAD_ASCON_ROR(t3, 17);
    x[4] = t4 ^ AEAD_ASCON_ROR(t4, 7) ^ AEAD_ASCON_ROR(t4, 41);
}

/* Round constant c_i for 0 <= i < 12 (SP 800-232 Table 5). */
AEAD_INLINE uint64_t aead_ascon_round_constant(unsigned i)
{
    static const uint64_t rc[AEAD_ASCON_ROUNDS] = {
        0xf0ull, 0xe1ull, 0xd2ull, 0xc3ull, 0xb4ull, 0xa5ull,
        0x96ull, 0x87ull, 0x78ull, 0x69ull, 0x5aull, 0x4bull
    };

    return rc[i];
}

/* p[12] starting at round `first` (0 for the full 12 rounds, 4 for p[8]). */
AEAD_INLINE void aead_ascon_p(uint64_t x[5], unsigned first)
{
    unsigned r;

    for (r = first; r < AEAD_ASCON_ROUNDS; r++) {
        aead_ascon_round(x, aead_ascon_round_constant(r));
    }
}

/* p[12]: initialisation and finalisation of every variant. */
AEAD_INLINE void aead_ascon_p12(uint64_t x[5])
{
    aead_ascon_p(x, 0u);
}

/* p[8]: the eight-round permutation, rounds 4..11. */
AEAD_INLINE void aead_ascon_p8(uint64_t x[5])
{
    aead_ascon_p(x, 4u);
}

#ifdef __cplusplus
}
#endif

#endif /* AEAD_ASCON_INTERNAL_H */
