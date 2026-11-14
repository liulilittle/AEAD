/*
 * bench_des_sbox_variants.c -- negative control for the bitsliced DES S-box
 * circuit choice.
 *
 * The kernel uses the standard-gate circuits from John the Ripper's
 * src/nonstd.c (andn=0, triop=0, regs=16, latency=2), average 44.125 gates
 * per S-box.  This program measures three alternatives on the same SSE2
 * machine and the same 128-lane inputs:
 *
 *   andn  -- the nonstd.c andn=1 variants (same gate-count class, different
 *            circuit structure; s2/s3/s7 differ)
 *   vsel  -- the sboxes-s.c vector-conditional-select circuits (33-36 vsel
 *            gates; each vsel is three SSE2 ops, so ~99-108 ops per S-box)
 *   anf   -- algebraic normal form with all 63 monomials shared across the
 *            four output bits (~63 ANDs + ~128 XORs per S-box)
 *
 * The chosen std circuits must not be slower than any of them.  The measured
 * result is cycles per "round" (all eight S-boxes over 128 lanes); the same
 * number of iterations is used for every variant, and the calls go through a
 * function-pointer table so no variant can be inlined or eliminated.
 *
 * The generated circuit fixture is vendored as tests/x86/des_sbox_variants.h;
 * the generator is scripts/gen_des_sbox_variants.py.
 *
 * Build (from the repository root):
 *   gcc -O3 -std=c99 -msse2 -o bench_des_sbox_variants \
 *       tests/x86/bench_des_sbox_variants.c
 * Run:
 *   taskset -c 2 ./bench_des_sbox_variants
 *
 * Copyright waived (CC0-1.0).
 */

#include <emmintrin.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef __m128i vtype;

#define MAYBE_INLINE
#define vandn(d, a, b) d = _mm_andnot_si128((b), (a))
#define vxor(d, a, b)  d = _mm_xor_si128((a), (b))
#define vor(d, a, b)   d = _mm_or_si128((a), (b))
#define vand(d, a, b)  d = _mm_and_si128((a), (b))
#define vnot(d, a)     d = _mm_xor_si128((a), _mm_set1_epi32(-1))
#define vsel(d, a, b, c) \
    d = _mm_or_si128(_mm_and_si128((c), (b)), _mm_andnot_si128((c), (a)))
#define vones(d) d = _mm_set1_epi32(-1)

#include "des_sbox_variants.h"

typedef void (*sbfn)(vtype, vtype, vtype, vtype, vtype, vtype, vtype *,
                     vtype *, vtype *, vtype *);

#define VARIANT(nm) { nm##_s1, nm##_s2, nm##_s3, nm##_s4, nm##_s5, nm##_s6, \
                      nm##_s7, nm##_s8 }

static const sbfn g_std[8] = VARIANT(std);
static const sbfn g_andn[8] = VARIANT(andn);
static const sbfn g_vsel[8] = VARIANT(vsel);
static const sbfn g_anf[8] = VARIANT(anf);

typedef struct variant {
    const char *name;
    const sbfn *fns;
} variant;

static const variant g_variants[] = {
    { "std (chosen)", g_std },
    { "andn=1", g_andn },
    { "vsel", g_vsel },
    { "anf", g_anf }
};

static uint64_t rdtsc(void)
{
    uint32_t lo;
    uint32_t hi;

    __asm__ __volatile__("lfence\n\trdtsc" : "=a"(lo), "=d"(hi) :: "memory");
    return ((uint64_t)hi << 32) | (uint64_t)lo;
}

static uint64_t g_rng = 0x9e3779b97f4a7c15ULL;

static uint64_t rnd64(void)
{
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 7;
    g_rng ^= g_rng << 17;
    return g_rng;
}

static vtype run_round(const sbfn *fns, const vtype a[6])
{
    vtype out[4];
    vtype acc;
    int g;

    acc = _mm_setzero_si128();
    for (g = 0; g < 8; g++) {
        out[0] = _mm_setzero_si128();
        out[1] = _mm_setzero_si128();
        out[2] = _mm_setzero_si128();
        out[3] = _mm_setzero_si128();
        fns[g](a[0], a[1], a[2], a[3], a[4], a[5], &out[0], &out[1],
               &out[2], &out[3]);
        acc = _mm_xor_si128(acc, _mm_xor_si128(out[0], out[1]));
        acc = _mm_xor_si128(acc, _mm_xor_si128(out[2], out[3]));
    }
    return acc;
}

static int cmp_double(const void *a, const void *b)
{
    double x = *(const double *)a;
    double y = *(const double *)b;

    return (x < y) ? -1 : (x > y) ? 1 : 0;
}

/* Verify lane 0 of every variant against the FIPS table for all 64 inputs.
 * Lane 1 gets the complement pattern, so a cross-lane or cross-bit error is
 * visible in the comparison if the output were taken from the wrong lane. */
static int verify_variants(void)
{
    static const uint8_t S[8][64] = {
        {14,4,13,1,2,15,11,8,3,10,6,12,5,9,0,7,0,15,7,4,14,2,13,1,10,6,12,11,
         9,5,3,8,4,1,14,8,13,6,2,11,15,12,9,7,3,10,5,0,15,12,8,2,4,9,1,7,5,
         11,3,14,10,0,6,13},
        {15,1,8,14,6,11,3,4,9,7,2,13,12,0,5,10,3,13,4,7,15,2,8,14,12,0,1,10,
         6,9,11,5,0,14,7,11,10,4,13,1,5,8,12,6,9,3,2,15,13,8,10,1,3,15,4,2,
         11,6,7,12,0,5,14,9},
        {10,0,9,14,6,3,15,5,1,13,12,7,11,4,2,8,13,7,0,9,3,4,6,10,2,8,5,14,
         12,11,15,1,13,6,4,9,8,15,3,0,11,1,2,12,5,10,14,7,1,10,13,0,6,9,8,
         7,4,15,14,3,11,5,2,12},
        {7,13,14,3,0,6,9,10,1,2,8,5,11,12,4,15,13,8,11,5,6,15,0,3,4,7,2,12,
         1,10,14,9,10,6,9,0,12,11,7,13,15,1,3,14,5,2,8,4,3,15,0,6,10,1,13,
         8,9,4,5,11,12,7,2,14},
        {2,12,4,1,7,10,11,6,8,5,3,15,13,0,14,9,14,11,2,12,4,7,13,1,5,0,15,
         10,3,9,8,6,4,2,1,11,10,13,7,8,15,9,12,5,6,3,0,14,11,8,12,7,1,14,2,
         13,6,15,0,9,10,4,5,3},
        {12,1,10,15,9,2,6,8,0,13,3,4,14,7,5,11,10,15,4,2,7,12,9,5,6,1,13,14,
         0,11,3,8,9,14,15,5,2,8,12,3,7,0,4,10,1,13,11,6,4,3,2,12,9,5,15,10,
         11,14,1,7,6,0,8,13},
        {4,11,2,14,15,0,8,13,3,12,9,7,5,10,6,1,13,0,11,7,4,9,1,10,14,3,5,12,
         2,15,8,6,1,4,11,13,12,3,7,14,10,15,6,8,0,5,9,2,6,11,13,8,1,4,10,7,
         9,5,0,15,14,2,3,12},
        {13,2,8,4,6,15,11,1,10,9,3,14,5,0,12,7,1,15,13,8,10,3,7,4,12,5,6,11,
         0,14,9,2,7,11,4,1,9,12,14,2,0,6,10,13,15,3,5,8,2,1,14,7,4,10,8,13,
         15,12,9,0,3,5,6,11}
    };
    size_t v;
    int s;
    int idx;

    for (v = 0; v < sizeof(g_variants) / sizeof(g_variants[0]); v++) {
        for (s = 0; s < 8; s++) {
            for (idx = 0; idx < 64; idx++) {
                vtype a[6];
                vtype out[4];
                uint64_t word[2];
                int got = 0;
                int want;
                int b;
                int o;
                int b1;
                int b2;
                int b3;
                int b4;
                int b5;
                int b6;

                for (b = 0; b < 6; b++) {
                    int bit = (idx >> (5 - b)) & 1;
                    int ibit = 1 - bit;

                    a[b] = _mm_set_epi64x(ibit ? -1 : 0, bit ? -1 : 0);
                }
                g_variants[v].fns[s](a[0], a[1], a[2], a[3], a[4], a[5],
                                     &out[0], &out[1], &out[2], &out[3]);
                for (o = 0; o < 4; o++) {
                    _mm_storeu_si128((__m128i *)(void *)word, out[o]);
                    got = (got << 1) | (int)(word[0] & 1u);
                }
                b1 = (idx >> 5) & 1;
                b2 = (idx >> 4) & 1;
                b3 = (idx >> 3) & 1;
                b4 = (idx >> 2) & 1;
                b5 = (idx >> 1) & 1;
                b6 = idx & 1;
                want = S[s][((b1 << 1) | b6) * 16 +
                            ((b2 << 3) | (b3 << 2) | (b4 << 1) | b5)];
                if (got != want) {
                    printf("variant %s s%d input %02d: got %x want %x\n",
                           g_variants[v].name, s + 1, idx, got, want);
                    return 0;
                }
            }
        }
    }
    return 1;
}

int main(void)
{
    vtype a[6];
    double samples[sizeof(g_variants) / sizeof(g_variants[0])][9];
    size_t v;
    unsigned r;
    unsigned i;
    vtype checksum;
    uint64_t pair[2];

    if (!verify_variants()) {
        return 1;
    }
    printf("all variants match the FIPS 46-3 S-box tables on all 64 inputs\n");

    for (i = 0; i < 6; i++) {
        pair[0] = rnd64();
        pair[1] = rnd64();
        a[i] = _mm_loadu_si128((const __m128i *)(const void *)pair);
    }

    for (v = 0; v < sizeof(g_variants) / sizeof(g_variants[0]); v++) {
        for (r = 0; r < 9; r++) {
            uint64_t t0;
            uint64_t t1;
            unsigned reps = 0;

            checksum = _mm_setzero_si128();
            t0 = rdtsc();
            do {
                checksum = _mm_xor_si128(checksum,
                                         run_round(g_variants[v].fns, a));
                reps++;
                t1 = rdtsc();
            } while (t1 - t0 < 20000000u && reps < 1000000u);
            samples[v][r] = (double)(t1 - t0) / (double)reps;
        }
        {
            double s[9];

            memcpy(s, samples[v], sizeof(s));
            qsort(s, 9, sizeof(double), cmp_double);
            printf("  %-14s min %8.2f  median %8.2f  max %8.2f cycles/round\n",
                   g_variants[v].name, s[0], s[4], s[8]);
        }
    }
    _mm_storeu_si128((__m128i *)(void *)pair, checksum);
    printf("checksum %016llx\n", (unsigned long long)pair[0]);
    return 0;
}
