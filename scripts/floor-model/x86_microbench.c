/*
 * x86_microbench.c -- local microbenchmark for x86 instruction
 * latency / throughput, the MEAS source for scripts/floor-model/x86_costs.py.
 *
 * Not part of the shipped library.  Measures in TSC ticks (constant 2.495 GHz
 * on the reference host), then reports the core/TSC ratio from a dependent
 * 64-bit ADD chain (latency 1 core cycle) so every figure can be read either
 * way.  Minimum of REPS runs; warm-up before the first timed repetition.
 *
 * Build: gcc -std=c99 -O2 -march=native -maes -o x86_microbench x86_microbench.c
 * Run:   taskset -c 2 ./x86_microbench
 *
 * Throughput loops use NAMED registers (never arrays indexed by a loop
 * variable) so the compiler keeps them in vector registers instead of
 * spilling to the stack.  Inputs are varied with a counter XOR so the compiler
 * cannot hoist or CSE the measured instruction out of the loop.
 *
 * Copyright waived (CC0-1.0).
 */

#include <stdio.h>
#include <stdint.h>
#include <x86intrin.h>

static volatile uint8_t sink;

#define REPS 11

static inline uint64_t rd(void)
{
    _mm_lfence();
    return __rdtsc();
}

static double best_of(double *s, int n)
{
    double b = s[0];
    int i;

    for (i = 1; i < n; i++) {
        if (s[i] < b) {
            b = s[i];
        }
    }
    return b;
}

static void warm(void)
{
    volatile uint64_t x = 0;
    int i;

    for (i = 0; i < 40000000; i++) {
        x = x + (uint64_t)i;
    }
    sink ^= (uint8_t)x;
}

/* ------------------------------------------------------------------ */
/* Reference: dependent 64-bit ADD chain, latency 1 core cycle.        */
/* ------------------------------------------------------------------ */
static double add_lat(void)
{
    double s[REPS];
    int r;

    for (r = 0; r < REPS; r++) {
        uint64_t x = 1;
        uint64_t t0 = rd();
        int i;

        for (i = 0; i < 2000000; i++) {
            __asm__ volatile("addq $1, %0" : "+r"(x));
        }
        s[r] = (double)(rd() - t0) / 2000000.0;
        sink ^= (uint8_t)x;
    }
    return best_of(s, REPS);
}

static double rdtsc_overhead(void)
{
    double s[REPS];
    int r;

    for (r = 0; r < REPS; r++) {
        uint64_t t0 = rd();
        uint64_t t1 = rd();
        uint64_t t2 = rd();
        uint64_t t3 = rd();

        s[r] = (double)((t3 - t0) - (t2 - t1)) / 2.0;
    }
    return best_of(s, REPS);
}

/* ------------------------------------------------------------------ */
/* AESENC (128-bit).                                                   */
/* ------------------------------------------------------------------ */
static double aesenc_lat(void)
{
    double s[REPS];
    int r;

    for (r = 0; r < REPS; r++) {
        __m128i k = _mm_set1_epi32(0x11223344);
        __m128i x = _mm_set1_epi32(0);
        uint64_t t0 = rd();
        int i;

        for (i = 0; i < 1000000; i++) {
            x = _mm_aesenc_si128(x, k);
        }
        s[r] = (double)(rd() - t0) / 1000000.0;
        sink ^= (uint8_t)_mm_cvtsi128_si32(x);
    }
    return best_of(s, REPS);
}

static double aesenc_tput(void)
{
    double s[REPS];
    int r;

    for (r = 0; r < REPS; r++) {
        __m128i k = _mm_set1_epi32(0x11223344);
        __m128i x0 = _mm_set1_epi32(0), x1 = _mm_set1_epi32(1);
        __m128i x2 = _mm_set1_epi32(2), x3 = _mm_set1_epi32(3);
        __m128i x4 = _mm_set1_epi32(4), x5 = _mm_set1_epi32(5);
        __m128i x6 = _mm_set1_epi32(6), x7 = _mm_set1_epi32(7);
        uint64_t t0 = rd();
        int i;

        for (i = 0; i < 200000; i++) {
            x0 = _mm_aesenc_si128(x0, k);
            x1 = _mm_aesenc_si128(x1, k);
            x2 = _mm_aesenc_si128(x2, k);
            x3 = _mm_aesenc_si128(x3, k);
            x4 = _mm_aesenc_si128(x4, k);
            x5 = _mm_aesenc_si128(x5, k);
            x6 = _mm_aesenc_si128(x6, k);
            x7 = _mm_aesenc_si128(x7, k);
        }
        s[r] = (double)(rd() - t0) / (200000.0 * 8.0);
        sink ^= (uint8_t)_mm_cvtsi128_si32(_mm_xor_si128(
            _mm_xor_si128(_mm_xor_si128(x0, x1), _mm_xor_si128(x2, x3)),
            _mm_xor_si128(_mm_xor_si128(x4, x5), _mm_xor_si128(x6, x7))));
    }
    return best_of(s, REPS);
}

/* ------------------------------------------------------------------ */
/* VAESENC (256-bit and 512-bit).                                      */
/* ------------------------------------------------------------------ */
static double vaesenc256_lat(void)
{
    double s[REPS];
    int r;

    for (r = 0; r < REPS; r++) {
        __m256i k = _mm256_set1_epi32(0x11223344);
        __m256i x = _mm256_set1_epi32(0);
        uint64_t t0 = rd();
        int i;

        for (i = 0; i < 1000000; i++) {
            x = _mm256_aesenc_epi128(x, k);
        }
        s[r] = (double)(rd() - t0) / 1000000.0;
        sink ^= (uint8_t)_mm256_extract_epi32(x, 0);
    }
    return best_of(s, REPS);
}

static double vaesenc256_tput(void)
{
    double s[REPS];
    int r;

    for (r = 0; r < REPS; r++) {
        __m256i k = _mm256_set1_epi32(0x11223344);
        __m256i x0 = _mm256_set1_epi32(0), x1 = _mm256_set1_epi32(1);
        __m256i x2 = _mm256_set1_epi32(2), x3 = _mm256_set1_epi32(3);
        __m256i x4 = _mm256_set1_epi32(4), x5 = _mm256_set1_epi32(5);
        __m256i x6 = _mm256_set1_epi32(6), x7 = _mm256_set1_epi32(7);
        uint64_t t0 = rd();
        int i;

        for (i = 0; i < 200000; i++) {
            x0 = _mm256_aesenc_epi128(x0, k);
            x1 = _mm256_aesenc_epi128(x1, k);
            x2 = _mm256_aesenc_epi128(x2, k);
            x3 = _mm256_aesenc_epi128(x3, k);
            x4 = _mm256_aesenc_epi128(x4, k);
            x5 = _mm256_aesenc_epi128(x5, k);
            x6 = _mm256_aesenc_epi128(x6, k);
            x7 = _mm256_aesenc_epi128(x7, k);
        }
        s[r] = (double)(rd() - t0) / (200000.0 * 8.0);
        sink ^= (uint8_t)_mm256_extract_epi32(_mm256_xor_si256(
            _mm256_xor_si256(_mm256_xor_si256(x0, x1), _mm256_xor_si256(x2, x3)),
            _mm256_xor_si256(_mm256_xor_si256(x4, x5), _mm256_xor_si256(x6, x7))),
            0);
    }
    return best_of(s, REPS);
}

static double vaesenc512_lat(void)
{
    double s[REPS];
    int r;

    for (r = 0; r < REPS; r++) {
        __m512i k = _mm512_set1_epi32(0x11223344);
        __m512i x = _mm512_set1_epi32(0);
        uint64_t t0 = rd();
        int i;

        for (i = 0; i < 1000000; i++) {
            x = _mm512_aesenc_epi128(x, k);
        }
        s[r] = (double)(rd() - t0) / 1000000.0;
        sink ^= (uint8_t)_mm512_cvtsi512_si32(x);
    }
    return best_of(s, REPS);
}

static double vaesenc512_tput(void)
{
    double s[REPS];
    int r;

    for (r = 0; r < REPS; r++) {
        __m512i k = _mm512_set1_epi32(0x11223344);
        __m512i x0 = _mm512_set1_epi32(0), x1 = _mm512_set1_epi32(1);
        __m512i x2 = _mm512_set1_epi32(2), x3 = _mm512_set1_epi32(3);
        __m512i x4 = _mm512_set1_epi32(4), x5 = _mm512_set1_epi32(5);
        __m512i x6 = _mm512_set1_epi32(6), x7 = _mm512_set1_epi32(7);
        uint64_t t0 = rd();
        int i;

        for (i = 0; i < 200000; i++) {
            x0 = _mm512_aesenc_epi128(x0, k);
            x1 = _mm512_aesenc_epi128(x1, k);
            x2 = _mm512_aesenc_epi128(x2, k);
            x3 = _mm512_aesenc_epi128(x3, k);
            x4 = _mm512_aesenc_epi128(x4, k);
            x5 = _mm512_aesenc_epi128(x5, k);
            x6 = _mm512_aesenc_epi128(x6, k);
            x7 = _mm512_aesenc_epi128(x7, k);
        }
        s[r] = (double)(rd() - t0) / (200000.0 * 8.0);
        sink ^= (uint8_t)_mm512_cvtsi512_si32(_mm512_xor_si512(
            _mm512_xor_si512(_mm512_xor_si512(x0, x1), _mm512_xor_si512(x2, x3)),
            _mm512_xor_si512(_mm512_xor_si512(x4, x5), _mm512_xor_si512(x6, x7))));
    }
    return best_of(s, REPS);
}

/* ------------------------------------------------------------------ */
/* PCLMULQDQ / VPCLMULQDQ.                                             */
/* ------------------------------------------------------------------ */
static double pclmul128_lat(void)
{
    double s[REPS];
    int r;

    for (r = 0; r < REPS; r++) {
        __m128i a = _mm_set1_epi64x(3), b = _mm_set1_epi64x(5);
        uint64_t t0 = rd();
        int i;

        for (i = 0; i < 1000000; i++) {
            a = _mm_clmulepi64_si128(a, b, 0x00);
        }
        s[r] = (double)(rd() - t0) / 1000000.0;
        sink ^= (uint8_t)_mm_cvtsi128_si32(a);
    }
    return best_of(s, REPS);
}

static double pclmul128_tput(void)
{
    double s[REPS];
    int r;

    for (r = 0; r < REPS; r++) {
        __m128i a0 = _mm_set1_epi64x(1), a1 = _mm_set1_epi64x(2);
        __m128i a2 = _mm_set1_epi64x(3), a3 = _mm_set1_epi64x(4);
        __m128i a4 = _mm_set1_epi64x(5), a5 = _mm_set1_epi64x(6);
        __m128i a6 = _mm_set1_epi64x(7), a7 = _mm_set1_epi64x(8);
        __m128i x0 = _mm_setzero_si128(), x1 = _mm_setzero_si128();
        __m128i x2 = _mm_setzero_si128(), x3 = _mm_setzero_si128();
        __m128i x4 = _mm_setzero_si128(), x5 = _mm_setzero_si128();
        __m128i x6 = _mm_setzero_si128(), x7 = _mm_setzero_si128();
        __m128i b = _mm_set1_epi64x(5);
        const __m128i one = _mm_set1_epi64x(1);
        uint64_t t0 = rd();
        int i;

        for (i = 0; i < 200000; i++) {
            b = _mm_xor_si128(b, one);
            x0 = _mm_xor_si128(x0, _mm_clmulepi64_si128(a0, b, 0x00));
            x1 = _mm_xor_si128(x1, _mm_clmulepi64_si128(a1, b, 0x00));
            x2 = _mm_xor_si128(x2, _mm_clmulepi64_si128(a2, b, 0x00));
            x3 = _mm_xor_si128(x3, _mm_clmulepi64_si128(a3, b, 0x00));
            x4 = _mm_xor_si128(x4, _mm_clmulepi64_si128(a4, b, 0x00));
            x5 = _mm_xor_si128(x5, _mm_clmulepi64_si128(a5, b, 0x00));
            x6 = _mm_xor_si128(x6, _mm_clmulepi64_si128(a6, b, 0x00));
            x7 = _mm_xor_si128(x7, _mm_clmulepi64_si128(a7, b, 0x00));
        }
        s[r] = (double)(rd() - t0) / (200000.0 * 8.0);
        sink ^= (uint8_t)_mm_cvtsi128_si32(_mm_xor_si128(
            _mm_xor_si128(_mm_xor_si128(x0, x1), _mm_xor_si128(x2, x3)),
            _mm_xor_si128(_mm_xor_si128(x4, x5), _mm_xor_si128(x6, x7))));
    }
    return best_of(s, REPS);
}

static double vpclmul512_lat(void)
{
    double s[REPS];
    int r;

    for (r = 0; r < REPS; r++) {
        __m512i a = _mm512_set1_epi64(3), b = _mm512_set1_epi64(5);
        uint64_t t0 = rd();
        int i;

        for (i = 0; i < 1000000; i++) {
            a = _mm512_clmulepi64_epi128(a, b, 0x00);
        }
        s[r] = (double)(rd() - t0) / 1000000.0;
        sink ^= (uint8_t)_mm512_cvtsi512_si32(a);
    }
    return best_of(s, REPS);
}

/* Fresh-register form: one CLMUL per destination, no dependency. */
static double vpclmul512_tput(void)
{
    double s[REPS];
    int r;

    for (r = 0; r < REPS; r++) {
        __m512i a0 = _mm512_set1_epi64(1), a1 = _mm512_set1_epi64(2);
        __m512i a2 = _mm512_set1_epi64(3), a3 = _mm512_set1_epi64(4);
        __m512i a4 = _mm512_set1_epi64(5), a5 = _mm512_set1_epi64(6);
        __m512i a6 = _mm512_set1_epi64(7), a7 = _mm512_set1_epi64(8);
        __m512i x0 = _mm512_setzero_si512(), x1 = _mm512_setzero_si512();
        __m512i x2 = _mm512_setzero_si512(), x3 = _mm512_setzero_si512();
        __m512i x4 = _mm512_setzero_si512(), x5 = _mm512_setzero_si512();
        __m512i x6 = _mm512_setzero_si512(), x7 = _mm512_setzero_si512();
        __m512i c = _mm512_setzero_si512();
        const __m512i one = _mm512_set1_epi64(1);
        uint64_t t0 = rd();
        int i;

        for (i = 0; i < 200000; i++) {
            c = _mm512_xor_si512(c, one);
            x0 = _mm512_clmulepi64_epi128(a0, c, 0x00);
            x1 = _mm512_clmulepi64_epi128(a1, c, 0x00);
            x2 = _mm512_clmulepi64_epi128(a2, c, 0x00);
            x3 = _mm512_clmulepi64_epi128(a3, c, 0x00);
            x4 = _mm512_clmulepi64_epi128(a4, c, 0x00);
            x5 = _mm512_clmulepi64_epi128(a5, c, 0x00);
            x6 = _mm512_clmulepi64_epi128(a6, c, 0x00);
            x7 = _mm512_clmulepi64_epi128(a7, c, 0x00);
        }
        s[r] = (double)(rd() - t0) / (200000.0 * 8.0);
        sink ^= (uint8_t)_mm512_cvtsi512_si32(_mm512_xor_si512(
            _mm512_xor_si512(_mm512_xor_si512(x0, x1), _mm512_xor_si512(x2, x3)),
            _mm512_xor_si512(_mm512_xor_si512(x4, x5), _mm512_xor_si512(x6, x7))));
    }
    return best_of(s, REPS);
}

/* GHASH shape: CLMUL XOR-accumulated into the destination register. */
static double vpclmul512_xor_tput(void)
{
    double s[REPS];
    int r;

    for (r = 0; r < REPS; r++) {
        __m512i a0 = _mm512_set1_epi64(1), a1 = _mm512_set1_epi64(2);
        __m512i a2 = _mm512_set1_epi64(3), a3 = _mm512_set1_epi64(4);
        __m512i a4 = _mm512_set1_epi64(5), a5 = _mm512_set1_epi64(6);
        __m512i a6 = _mm512_set1_epi64(7), a7 = _mm512_set1_epi64(8);
        __m512i x0 = _mm512_setzero_si512(), x1 = _mm512_setzero_si512();
        __m512i x2 = _mm512_setzero_si512(), x3 = _mm512_setzero_si512();
        __m512i x4 = _mm512_setzero_si512(), x5 = _mm512_setzero_si512();
        __m512i x6 = _mm512_setzero_si512(), x7 = _mm512_setzero_si512();
        __m512i c = _mm512_setzero_si512();
        const __m512i one = _mm512_set1_epi64(1);
        uint64_t t0 = rd();
        int i;

        for (i = 0; i < 200000; i++) {
            c = _mm512_xor_si512(c, one);
            x0 = _mm512_xor_si512(x0, _mm512_clmulepi64_epi128(a0, c, 0x00));
            x1 = _mm512_xor_si512(x1, _mm512_clmulepi64_epi128(a1, c, 0x00));
            x2 = _mm512_xor_si512(x2, _mm512_clmulepi64_epi128(a2, c, 0x00));
            x3 = _mm512_xor_si512(x3, _mm512_clmulepi64_epi128(a3, c, 0x00));
            x4 = _mm512_xor_si512(x4, _mm512_clmulepi64_epi128(a4, c, 0x00));
            x5 = _mm512_xor_si512(x5, _mm512_clmulepi64_epi128(a5, c, 0x00));
            x6 = _mm512_xor_si512(x6, _mm512_clmulepi64_epi128(a6, c, 0x00));
            x7 = _mm512_xor_si512(x7, _mm512_clmulepi64_epi128(a7, c, 0x00));
        }
        s[r] = (double)(rd() - t0) / (200000.0 * 8.0);
        sink ^= (uint8_t)_mm512_cvtsi512_si32(_mm512_xor_si512(
            _mm512_xor_si512(_mm512_xor_si512(x0, x1), _mm512_xor_si512(x2, x3)),
            _mm512_xor_si512(_mm512_xor_si512(x4, x5), _mm512_xor_si512(x6, x7))));
    }
    return best_of(s, REPS);
}

/* GHASH accum4 shape: 4 CLMULs + 3 XORs per 512-bit group. */
static double vpclmul512_accum4_tput(void)
{
    double s[REPS];
    int r;

    for (r = 0; r < REPS; r++) {
        __m512i b = _mm512_set1_epi64(3), h = _mm512_set1_epi64(5);
        const __m512i one = _mm512_set1_epi64(1);
        __m512i p00 = _mm512_setzero_si512(), p11 = _mm512_setzero_si512();
        __m512i mid = _mm512_setzero_si512();
        uint64_t t0 = rd();
        int i;

        for (i = 0; i < 200000; i++) {
            b = _mm512_xor_si512(b, one);
            p00 = _mm512_xor_si512(p00, _mm512_clmulepi64_epi128(b, h, 0x00));
            p11 = _mm512_xor_si512(p11, _mm512_clmulepi64_epi128(b, h, 0x11));
            mid = _mm512_xor_si512(mid, _mm512_xor_si512(
                _mm512_clmulepi64_epi128(b, h, 0x01),
                _mm512_clmulepi64_epi128(b, h, 0x10)));
        }
        s[r] = (double)(rd() - t0) / (200000.0 * 4.0);
        sink ^= (uint8_t)_mm512_cvtsi512_si32(
            _mm512_xor_si512(p00, _mm512_xor_si512(p11, mid)));
    }
    return best_of(s, REPS);
}

static double vpclmul256_tput(void)
{
    double s[REPS];
    int r;

    for (r = 0; r < REPS; r++) {
        __m256i a0 = _mm256_set1_epi64x(1), a1 = _mm256_set1_epi64x(2);
        __m256i a2 = _mm256_set1_epi64x(3), a3 = _mm256_set1_epi64x(4);
        __m256i a4 = _mm256_set1_epi64x(5), a5 = _mm256_set1_epi64x(6);
        __m256i a6 = _mm256_set1_epi64x(7), a7 = _mm256_set1_epi64x(8);
        __m256i x0 = _mm256_setzero_si256(), x1 = _mm256_setzero_si256();
        __m256i x2 = _mm256_setzero_si256(), x3 = _mm256_setzero_si256();
        __m256i x4 = _mm256_setzero_si256(), x5 = _mm256_setzero_si256();
        __m256i x6 = _mm256_setzero_si256(), x7 = _mm256_setzero_si256();
        __m256i c = _mm256_setzero_si256();
        const __m256i one = _mm256_set1_epi64x(1);
        uint64_t t0 = rd();
        int i;

        for (i = 0; i < 200000; i++) {
            c = _mm256_xor_si256(c, one);
            x0 = _mm256_clmulepi64_epi128(a0, c, 0x00);
            x1 = _mm256_clmulepi64_epi128(a1, c, 0x00);
            x2 = _mm256_clmulepi64_epi128(a2, c, 0x00);
            x3 = _mm256_clmulepi64_epi128(a3, c, 0x00);
            x4 = _mm256_clmulepi64_epi128(a4, c, 0x00);
            x5 = _mm256_clmulepi64_epi128(a5, c, 0x00);
            x6 = _mm256_clmulepi64_epi128(a6, c, 0x00);
            x7 = _mm256_clmulepi64_epi128(a7, c, 0x00);
        }
        s[r] = (double)(rd() - t0) / (200000.0 * 8.0);
        sink ^= (uint8_t)_mm256_extract_epi32(_mm256_xor_si256(
            _mm256_xor_si256(_mm256_xor_si256(x0, x1), _mm256_xor_si256(x2, x3)),
            _mm256_xor_si256(_mm256_xor_si256(x4, x5), _mm256_xor_si256(x6, x7))),
            0);
    }
    return best_of(s, REPS);
}

/* ------------------------------------------------------------------ */
/* Logic / moves.                                                      */
/* ------------------------------------------------------------------ */
static double vpxord512_tput(void)
{
    double s[REPS];
    int r;

    for (r = 0; r < REPS; r++) {
        __m512i a = _mm512_set1_epi32(1);
        __m512i x0 = _mm512_setzero_si512(), x1 = _mm512_setzero_si512();
        __m512i x2 = _mm512_setzero_si512(), x3 = _mm512_setzero_si512();
        __m512i x4 = _mm512_setzero_si512(), x5 = _mm512_setzero_si512();
        __m512i x6 = _mm512_setzero_si512(), x7 = _mm512_setzero_si512();
        uint64_t t0 = rd();
        int i;

        for (i = 0; i < 200000; i++) {
            x0 = _mm512_xor_si512(x0, a);
            x1 = _mm512_xor_si512(x1, a);
            x2 = _mm512_xor_si512(x2, a);
            x3 = _mm512_xor_si512(x3, a);
            x4 = _mm512_xor_si512(x4, a);
            x5 = _mm512_xor_si512(x5, a);
            x6 = _mm512_xor_si512(x6, a);
            x7 = _mm512_xor_si512(x7, a);
        }
        s[r] = (double)(rd() - t0) / (200000.0 * 8.0);
        sink ^= (uint8_t)_mm512_cvtsi512_si32(_mm512_xor_si512(
            _mm512_xor_si512(_mm512_xor_si512(x0, x1), _mm512_xor_si512(x2, x3)),
            _mm512_xor_si512(_mm512_xor_si512(x4, x5), _mm512_xor_si512(x6, x7))));
    }
    return best_of(s, REPS);
}

static double vmovdqu512_load_tput(void)
{
    static __m512i buf[8] __attribute__((aligned(64)));
    double s[REPS];
    int r;

    for (r = 0; r < 8; r++) {
        buf[r] = _mm512_set1_epi32(r);
    }
    for (r = 0; r < REPS; r++) {
        __m512i x0, x1, x2, x3, x4, x5, x6, x7;
        uint64_t t0;
        int i;

        t0 = rd();
        for (i = 0; i < 200000; i++) {
            x0 = _mm512_loadu_si512((const void *)&buf[0]);
            x1 = _mm512_loadu_si512((const void *)&buf[1]);
            x2 = _mm512_loadu_si512((const void *)&buf[2]);
            x3 = _mm512_loadu_si512((const void *)&buf[3]);
            x4 = _mm512_loadu_si512((const void *)&buf[4]);
            x5 = _mm512_loadu_si512((const void *)&buf[5]);
            x6 = _mm512_loadu_si512((const void *)&buf[6]);
            x7 = _mm512_loadu_si512((const void *)&buf[7]);
            __asm__ volatile("" : "+x"(x0), "+x"(x1), "+x"(x2), "+x"(x3),
                                 "+x"(x4), "+x"(x5), "+x"(x6), "+x"(x7));
        }
        s[r] = (double)(rd() - t0) / (200000.0 * 8.0);
        sink ^= (uint8_t)_mm512_cvtsi512_si32(_mm512_xor_si512(
            _mm512_xor_si512(_mm512_xor_si512(x0, x1), _mm512_xor_si512(x2, x3)),
            _mm512_xor_si512(_mm512_xor_si512(x4, x5), _mm512_xor_si512(x6, x7))));
    }
    return best_of(s, REPS);
}

static double vmovdqu512_store_tput(void)
{
    static __m512i buf[8] __attribute__((aligned(64)));
    double s[REPS];
    int r;

    for (r = 0; r < REPS; r++) {
        __m512i v = _mm512_set1_epi32(r);
        uint64_t t0;
        int i;

        t0 = rd();
        for (i = 0; i < 200000; i++) {
            _mm512_storeu_si512((void *)&buf[0], v);
            _mm512_storeu_si512((void *)&buf[1], v);
            _mm512_storeu_si512((void *)&buf[2], v);
            _mm512_storeu_si512((void *)&buf[3], v);
            _mm512_storeu_si512((void *)&buf[4], v);
            _mm512_storeu_si512((void *)&buf[5], v);
            _mm512_storeu_si512((void *)&buf[6], v);
            _mm512_storeu_si512((void *)&buf[7], v);
            __asm__ volatile("" ::: "memory");
        }
        s[r] = (double)(rd() - t0) / (200000.0 * 8.0);
    }
    for (r = 0; r < 8; r++) {
        sink ^= (uint8_t)_mm512_cvtsi512_si32(buf[r]);
    }
    return best_of(s, REPS);
}

int main(void)
{
    double add, tsc;
    double a128l, a128t, v256l, v256t, v512l, v512t;
    double p128l, p128t, c512l, c512t, c512x, c512a4, c256t;
    double xort, ldt, stt;

    warm();

    add = add_lat();
    tsc = rdtsc_overhead();
    a128l = aesenc_lat();
    a128t = aesenc_tput();
    v256l = vaesenc256_lat();
    v256t = vaesenc256_tput();
    v512l = vaesenc512_lat();
    v512t = vaesenc512_tput();
    p128l = pclmul128_lat();
    p128t = pclmul128_tput();
    c512l = vpclmul512_lat();
    c512t = vpclmul512_tput();
    c512x = vpclmul512_xor_tput();
    c512a4 = vpclmul512_accum4_tput();
    c256t = vpclmul256_tput();
    xort = vpxord512_tput();
    ldt = vmovdqu512_load_tput();
    stt = vmovdqu512_store_tput();

    printf("add_chain_latency   = %.4f TSC  (reference, 1 core cycle)\n", add);
    printf("rdtsc_overhead      = %.4f TSC\n", tsc);
    printf("\n");
    printf("AESENC  128 lat=%.4f  thr=%.4f\n", a128l, a128t);
    printf("VAESENC 256 lat=%.4f  thr=%.4f\n", v256l, v256t);
    printf("VAESENC 512 lat=%.4f  thr=%.4f\n", v512l, v512t);
    printf("PCLMUL  128 lat=%.4f  thr=%.4f\n", p128l, p128t);
    printf("VPCLMUL 512 lat=%.4f  thr=%.4f  xor=%.4f  accum4=%.4f\n",
           c512l, c512t, c512x, c512a4);
    printf("VPCLMUL 256 thr=%.4f\n", c256t);
    printf("VPXORD  512 thr=%.4f\n", xort);
    printf("VMOVDQU 512 load=%.4f  store=%.4f\n", ldt, stt);
    printf("\n");
    printf("core/TSC ratio = %.4f  (1 core cycle = %.4f TSC)\n",
           1.0 / add, add);
    printf("AESENC  128 lat=%.4f  thr=%.4f core\n", a128l / add, a128t / add);
    printf("VAESENC 256 lat=%.4f  thr=%.4f core\n", v256l / add, v256t / add);
    printf("VAESENC 512 lat=%.4f  thr=%.4f core\n", v512l / add, v512t / add);
    printf("PCLMUL  128 lat=%.4f  thr=%.4f core\n", p128l / add, p128t / add);
    printf("VPCLMUL 512 lat=%.4f  thr=%.4f  xor=%.4f  accum4=%.4f core\n",
           c512l / add, c512t / add, c512x / add, c512a4 / add);
    printf("VPCLMUL 256 thr=%.4f core\n", c256t / add);
    printf("VPXORD  512 thr=%.4f core\n", xort / add);
    printf("VMOVDQU 512 load=%.4f  store=%.4f core\n", ldt / add, stt / add);
    return 0;
}
