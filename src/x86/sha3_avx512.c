/*
 * sha3_avx512.c -- AVX-512 Keccak-f[1600] for SHA-3 and SHAKE.
 *
 * The 25 lanes are held as five 512-bit registers.  With a lane index of
 * x + 5y, register y holds lanes A[0..4][y]; the low five 64-bit lanes are
 * used and the upper three are ignored.  In this orientation:
 *
 *   theta  C[x] is the XOR of the five registers (one lane per x),
 *          D[x] = C[x-1] ^ rotl(C[x+1], 1), and every register is XORed with D.
 *   rho/pi is the only cross-register step: output register k, lane y comes
 *          from register y, lane x = 3*(k-3y) mod 5, rotated by r[x][y].
 *          Two VPERMI2Q plus one VPERMQ and two masked blends assemble each
 *          output register; VPROLVQ applies the five per-lane rotations.
 *   chi    operates on neighbouring lanes within each register.
 *   iota   XORs the round constant into lane 0 of register 0.
 *
 * The dispatch gate requires AVX512F && AVX512VL && AVX512BW together; this
 * file is compiled with those three flags by CMakeLists.txt.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_x86_digest_internal.h"

#include "../core/aead_internal.h"

#include <immintrin.h>

#include <stddef.h>
#include <stdint.h>

static const uint64_t aead_sha3_avx512_rc[24] = {
    0x0000000000000001ull, 0x0000000000008082ull,
    0x800000000000808aull, 0x8000000080008000ull,
    0x000000000000808bull, 0x0000000080000001ull,
    0x8000000080008081ull, 0x8000000000008009ull,
    0x000000000000008aull, 0x0000000000000088ull,
    0x0000000080008009ull, 0x000000008000000aull,
    0x000000008000808bull, 0x800000000000008bull,
    0x8000000000008089ull, 0x8000000000008003ull,
    0x8000000000008002ull, 0x8000000000000080ull,
    0x000000000000800aull, 0x800000008000000aull,
    0x8000000080008081ull, 0x8000000000008080ull,
    0x0000000080000001ull, 0x8000000080008008ull
};

/* Lane permutations within a five-lane register. */
static const uint64_t aead_sha3_avx512_p1[8] = { 1, 2, 3, 4, 0, 0, 0, 0 };
static const uint64_t aead_sha3_avx512_p2[8] = { 2, 3, 4, 0, 1, 0, 0, 0 };
static const uint64_t aead_sha3_avx512_p4[8] = { 4, 0, 1, 2, 3, 0, 0, 0 };

/* rho/pi gather tables: output register k, lane y <- register y, lane x. */
static const uint64_t aead_sha3_avx512_idx01[5][8] = {
    { 0ull, 9ull, 0ull, 0ull, 0ull, 0ull, 0ull, 0ull },
    { 3ull, 12ull, 0ull, 0ull, 0ull, 0ull, 0ull, 0ull },
    { 1ull, 10ull, 0ull, 0ull, 0ull, 0ull, 0ull, 0ull },
    { 4ull, 8ull, 0ull, 0ull, 0ull, 0ull, 0ull, 0ull },
    { 2ull, 11ull, 0ull, 0ull, 0ull, 0ull, 0ull, 0ull }
};
static const uint64_t aead_sha3_avx512_idx23[5][8] = {
    { 0ull, 0ull, 2ull, 11ull, 0ull, 0ull, 0ull, 0ull },
    { 0ull, 0ull, 0ull, 9ull, 0ull, 0ull, 0ull, 0ull },
    { 0ull, 0ull, 3ull, 12ull, 0ull, 0ull, 0ull, 0ull },
    { 0ull, 0ull, 1ull, 10ull, 0ull, 0ull, 0ull, 0ull },
    { 0ull, 0ull, 4ull, 8ull, 0ull, 0ull, 0ull, 0ull }
};
static const uint64_t aead_sha3_avx512_idx4[5][8] = {
    { 0ull, 0ull, 0ull, 0ull, 4ull, 0ull, 0ull, 0ull },
    { 0ull, 0ull, 0ull, 0ull, 2ull, 0ull, 0ull, 0ull },
    { 0ull, 0ull, 0ull, 0ull, 0ull, 0ull, 0ull, 0ull },
    { 0ull, 0ull, 0ull, 0ull, 3ull, 0ull, 0ull, 0ull },
    { 0ull, 0ull, 0ull, 0ull, 1ull, 0ull, 0ull, 0ull }
};
static const uint64_t aead_sha3_avx512_rot[5][8] = {
    { 0ull, 44ull, 43ull, 21ull, 14ull, 0ull, 0ull, 0ull },
    { 28ull, 20ull, 3ull, 45ull, 61ull, 0ull, 0ull, 0ull },
    { 1ull, 6ull, 25ull, 8ull, 18ull, 0ull, 0ull, 0ull },
    { 27ull, 36ull, 10ull, 15ull, 56ull, 0ull, 0ull, 0ull },
    { 62ull, 55ull, 39ull, 41ull, 2ull, 0ull, 0ull, 0ull }
};

static __m512i aead_sha3_perm(const uint64_t idx[8], __m512i v)
{
    return _mm512_permutexvar_epi64(_mm512_loadu_si512((const void *)idx), v);
}

void aead_sha3_avx512_f1600(uint64_t state[25])
{
    __m512i r[5];
    __m512i out[5];
    __mmask8 m5 = (__mmask8)0x1Fu;
    unsigned y;
    unsigned round;

    for (y = 0u; y < 5u; y++) {
        r[y] = _mm512_maskz_loadu_epi64(m5, (const void *)(state + 5u * y));
    }

    for (round = 0u; round < 24u; round++) {
        __m512i c;
        __m512i d;
        unsigned k;

        /* theta */
        c = _mm512_xor_si512(r[0], r[1]);
        c = _mm512_xor_si512(c, r[2]);
        c = _mm512_xor_si512(c, r[3]);
        c = _mm512_xor_si512(c, r[4]);
        d = _mm512_xor_si512(
            aead_sha3_perm(aead_sha3_avx512_p4, c),
            _mm512_rol_epi64(aead_sha3_perm(aead_sha3_avx512_p1, c), 1));
        for (y = 0u; y < 5u; y++) {
            r[y] = _mm512_xor_si512(r[y], d);
        }

        /* rho + pi */
        for (k = 0u; k < 5u; k++) {
            __m512i a = _mm512_permutex2var_epi64(
                r[0], _mm512_loadu_si512((const void *)
                                         aead_sha3_avx512_idx01[k]), r[1]);
            __m512i b = _mm512_permutex2var_epi64(
                r[2], _mm512_loadu_si512((const void *)
                                         aead_sha3_avx512_idx23[k]), r[3]);
            __m512i v = aead_sha3_perm(aead_sha3_avx512_idx4[k], r[4]);

            v = _mm512_mask_blend_epi64((__mmask8)0x0Cu, v, b);
            v = _mm512_mask_blend_epi64((__mmask8)0x03u, v, a);
            out[k] = _mm512_rolv_epi64(
                v, _mm512_loadu_si512((const void *)aead_sha3_avx512_rot[k]));
        }
        for (k = 0u; k < 5u; k++) {
            r[k] = out[k];
        }

        /* chi */
        for (y = 0u; y < 5u; y++) {
            __m512i b1 = aead_sha3_perm(aead_sha3_avx512_p1, r[y]);
            __m512i b2 = aead_sha3_perm(aead_sha3_avx512_p2, r[y]);

            r[y] = _mm512_xor_si512(r[y], _mm512_andnot_si512(b1, b2));
        }

        /* iota */
        r[0] = _mm512_xor_si512(
            r[0], _mm512_setr_epi64((long long)aead_sha3_avx512_rc[round],
                                    0, 0, 0, 0, 0, 0, 0));
    }

    for (y = 0u; y < 5u; y++) {
        _mm512_mask_storeu_epi64((void *)(state + 5u * y), m5, r[y]);
    }
}
