/*
 * ctr_vaes512.c -- VAES backend with 512-bit registers: 16-way AES.
 *
 * Four zmm registers hold sixteen independent AES blocks (four 128-bit lanes
 * each), so one iteration consumes 256 bytes.  Each zmm covers blocks
 * (base + 4r) .. (base + 4r + 3) in lanes 0..3.
 *
 * Counter.  SP 800-38D inc32 increments the low 32 bits, big-endian, and the
 * carry must not reach the nonce.  The work register therefore keeps the
 * counter block with dword 3 in *native* (little-endian) byte order, so one
 * _mm512_add_epi32 per lane increments it with automatic 32-bit wraparound, and
 * one _mm512_shuffle_epi8 restores the big-endian block AES consumes.
 *
 * The per-lane increment constant must have its values in dword 3 ONLY.
 * _mm512_set1_epi32(x) would add x to every dword, i.e. into the nonce, which
 * is the defect that produced 225 of 240 wrong vectors in the probe phase.
 * CTR_OFF() below spells the pattern out for each register.
 *
 * Gating.  This file needs AVX-512F + VL + BW (for the byte-granular shifts
 * and shuffles) *and* VAES *and* VPCLMULQDQ, plus XCR0 enabling opmask and
 * the ZMM state.  aead_cpu.c tests the whole conjunction; a CPU that reports
 * VAES but not AVX-512 (qemu-x86_64 -cpu max does exactly that) never reaches
 * this code.
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_x86_internal.h"
#include "../core/aead_soft_internal.h"

#include <immintrin.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Number of zmm registers per iteration; 4 lanes each. */
#define AEAD_VAES512_REGS 16
#define AEAD_VAES512_BYTES (AEAD_VAES512_REGS * 64)

/* Counter offsets for register r: lane l is block (4r + l).  Only dword 3 of
 * each 128-bit lane is non-zero.  _mm512_set_epi32 takes the highest element
 * first, so the last four arguments are lane 0. */
#define CTR_OFF(r)                                                            \
    _mm512_set_epi32((4 * (r)) + 3, 0, 0, 0, (4 * (r)) + 2, 0, 0, 0,          \
                     (4 * (r)) + 1, 0, 0, 0, (4 * (r)) + 0, 0, 0, 0)

/* {0..11, 15, 14, 13, 12} per 128-bit lane: big-endian dword 3 -> native.
 * _mm512_set_epi8 takes the highest byte index first, so each lane's 16
 * arguments are mask[15] .. mask[0]. */
static __m512i ctr_bswap512(void)
{
    return _mm512_set_epi8(
        12, 13, 14, 15, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0,
        12, 13, 14, 15, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0,
        12, 13, 14, 15, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0,
        12, 13, 14, 15, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0);
}

static void ctr_add_be(uint8_t ctr[16], uint64_t n)
{
    uint64_t lo = aead_load_be64(ctr + 8) + n;

    aead_store_be64(ctr + 8, lo);
    if (lo < n) {
        aead_store_be64(ctr, aead_load_be64(ctr) + 1u);
    }
}

/* ------------------------------------------------------------------ */
/* Single block                                                        */
/* ------------------------------------------------------------------ */

void aead_avx512_encrypt_block(uint8_t out[16], const uint8_t in[16],
                               const uint8_t *rk, unsigned rounds)
{
    __m128i b = _mm_xor_si128(
        _mm_loadu_si128((const __m128i *)(const void *)in),
        _mm_loadu_si128((const __m128i *)(const void *)rk));
    unsigned r;

    for (r = 1u; r < rounds; r++) {
        b = _mm_aesenc_si128(
            b, _mm_loadu_si128((const __m128i *)(const void *)(rk + 16u * r)));
    }
    b = _mm_aesenclast_si128(
        b, _mm_loadu_si128((const __m128i *)(const void *)(rk + 16u * rounds)));
    _mm_storeu_si128((__m128i *)(void *)out, b);
}

void aead_avx512_decrypt_block(uint8_t out[16], const uint8_t in[16],
                               const uint8_t *rk, unsigned rounds)
{
    __m128i b = _mm_xor_si128(
        _mm_loadu_si128((const __m128i *)(const void *)in),
        _mm_loadu_si128((const __m128i *)(const void *)(rk + 16u * rounds)));
    unsigned r;

    for (r = rounds; r > 1u; r--) {
        b = _mm_aesdec_si128(
            b, _mm_aesimc_si128(_mm_loadu_si128(
                   (const __m128i *)(const void *)(rk + 16u * (r - 1u)))));
    }
    b = _mm_aesdeclast_si128(
        b, _mm_loadu_si128((const __m128i *)(const void *)rk));
    _mm_storeu_si128((__m128i *)(void *)out, b);
}

/* ------------------------------------------------------------------ */
/* CTR                                                                 */
/* ------------------------------------------------------------------ */

/*
 * always_inline: when this helper is emitted out of line (it has two callers
 * now), gcc passes `v` as a memory array and spills all sixteen counter blocks
 * to the stack, costing ~2x even for lengths with no tail.  Inlined, the
 * per-register loops unroll and `v[]` stays in zmm registers.
 */
static __inline __attribute__((__always_inline__)) void vaes16_encrypt(
    __m512i v[AEAD_VAES512_REGS], const uint8_t *rk, unsigned rounds)
{
    __m512i k = _mm512_broadcast_i32x4(
        _mm_loadu_si128((const __m128i *)(const void *)rk));
    unsigned i;
    unsigned r;

    for (i = 0u; i < AEAD_VAES512_REGS; i++) {
        v[i] = _mm512_xor_si512(v[i], k);
    }
    for (r = 1u; r < rounds; r++) {
        k = _mm512_broadcast_i32x4(_mm_loadu_si128(
            (const __m128i *)(const void *)(rk + 16u * r)));
        for (i = 0u; i < AEAD_VAES512_REGS; i++) {
            v[i] = _mm512_aesenc_epi128(v[i], k);
        }
    }
    k = _mm512_broadcast_i32x4(_mm_loadu_si128(
        (const __m128i *)(const void *)(rk + 16u * rounds)));
    for (i = 0u; i < AEAD_VAES512_REGS; i++) {
        v[i] = _mm512_aesenclast_epi128(v[i], k);
    }
}

/* Same, four registers: used by the tail, where a 16-way pass would spend
 * ~160 cycles of AES on a 158-byte remainder. */
static __inline __attribute__((__always_inline__)) void vaes4_encrypt(
    __m512i v[4], const uint8_t *rk, unsigned rounds)
{
    __m512i k = _mm512_broadcast_i32x4(
        _mm_loadu_si128((const __m128i *)(const void *)rk));
    unsigned i;
    unsigned r;

    for (i = 0u; i < 4u; i++) {
        v[i] = _mm512_xor_si512(v[i], k);
    }
    for (r = 1u; r < rounds; r++) {
        k = _mm512_broadcast_i32x4(_mm_loadu_si128(
            (const __m128i *)(const void *)(rk + 16u * r)));
        for (i = 0u; i < 4u; i++) {
            v[i] = _mm512_aesenc_epi128(v[i], k);
        }
    }
    k = _mm512_broadcast_i32x4(_mm_loadu_si128(
        (const __m128i *)(const void *)(rk + 16u * rounds)));
    for (i = 0u; i < 4u; i++) {
        v[i] = _mm512_aesenclast_epi128(v[i], k);
    }
}

/* Eight registers: the 512-byte tail step. */
static __inline __attribute__((__always_inline__)) void vaes8_encrypt(
    __m512i v[8], const uint8_t *rk, unsigned rounds)
{
    __m512i k = _mm512_broadcast_i32x4(
        _mm_loadu_si128((const __m128i *)(const void *)rk));
    unsigned i;
    unsigned r;

    for (i = 0u; i < 8u; i++) {
        v[i] = _mm512_xor_si512(v[i], k);
    }
    for (r = 1u; r < rounds; r++) {
        k = _mm512_broadcast_i32x4(_mm_loadu_si128(
            (const __m128i *)(const void *)(rk + 16u * r)));
        for (i = 0u; i < 8u; i++) {
            v[i] = _mm512_aesenc_epi128(v[i], k);
        }
    }
    k = _mm512_broadcast_i32x4(_mm_loadu_si128(
        (const __m128i *)(const void *)(rk + 16u * rounds)));
    for (i = 0u; i < 8u; i++) {
        v[i] = _mm512_aesenclast_epi128(v[i], k);
    }
}

/* One register: the final sub-64-byte tail step. */
static __inline __attribute__((__always_inline__)) void vaes1_encrypt(
    __m512i *v, const uint8_t *rk, unsigned rounds)
{
    __m512i k = _mm512_broadcast_i32x4(
        _mm_loadu_si128((const __m128i *)(const void *)rk));
    unsigned r;

    *v = _mm512_xor_si512(*v, k);
    for (r = 1u; r < rounds; r++) {
        k = _mm512_broadcast_i32x4(_mm_loadu_si128(
            (const __m128i *)(const void *)(rk + 16u * r)));
        *v = _mm512_aesenc_epi128(*v, k);
    }
    k = _mm512_broadcast_i32x4(_mm_loadu_si128(
        (const __m128i *)(const void *)(rk + 16u * rounds)));
    *v = _mm512_aesenclast_epi128(*v, k);
}

/*
 * Whole-chunk loop: processes AEAD_VAES512_BYTES (1024) bytes per iteration.
 * Returns the number of bytes consumed; a partial chunk is left for the tail.
 * noinline keeps the 16 counter blocks in zmm registers: when this loop and
 * the tail share one frame, gcc spills all sixteen to the stack and the kernel
 * measures ~2x slower even for lengths with no tail at all.
 */
static size_t __attribute__((noinline)) ctr_main_avx512(uint8_t *out,
                                                        const uint8_t *in,
                                                        size_t len,
                                                        uint8_t ctr[16],
                                                        const uint8_t *rk,
                                                        unsigned rounds)
{
    const __m512i bs = ctr_bswap512();
    size_t off = 0u;

    while (off + AEAD_VAES512_BYTES <= len) {
        uint32_t c32 = aead_load_be32(ctr + 12);
        __m512i base = _mm512_broadcast_i32x4(_mm_shuffle_epi8(
            _mm_loadu_si128((const __m128i *)(const void *)ctr),
            _mm_setr_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 15, 14, 13,
                          12)));
        __m512i v[AEAD_VAES512_REGS];
        unsigned i;

        if ((uint64_t)c32 + (AEAD_VAES512_REGS * 4u - 1u) > 0xffffffffu) {
            break;      /* low 32 bits would wrap inside this chunk */
        }
        /*
         * Unrolled by hand.  A `for (i...) switch (i)` form is NOT reliably
         * unrolled by gcc at -O3 with -mavx512*: the 16-way body is large, so
         * the loop survives with an indirect jump and the kernel measures
         * ~1.5x above its throughput floor.
         */
        v[0]  = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(0)),  bs);
        v[1]  = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(1)),  bs);
        v[2]  = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(2)),  bs);
        v[3]  = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(3)),  bs);
        v[4]  = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(4)),  bs);
        v[5]  = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(5)),  bs);
        v[6]  = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(6)),  bs);
        v[7]  = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(7)),  bs);
        v[8]  = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(8)),  bs);
        v[9]  = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(9)),  bs);
        v[10] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(10)), bs);
        v[11] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(11)), bs);
        v[12] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(12)), bs);
        v[13] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(13)), bs);
        v[14] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(14)), bs);
        v[15] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(15)), bs);
        vaes16_encrypt(v, rk, rounds);
        for (i = 0u; i < AEAD_VAES512_REGS; i++) {
            __m512i p = _mm512_loadu_si512(
                (const void *)(in + off + 64u * i));

            _mm512_storeu_si512((void *)(out + off + 64u * i),
                                _mm512_xor_si512(p, v[i]));
        }
        ctr_add_be(ctr, (uint64_t)AEAD_VAES512_REGS * 4u);
        off += AEAD_VAES512_BYTES;
    }
    return off;
}

/*
 * Tail: 0 < rem < AEAD_VAES512_BYTES bytes.
 *
 * The scalar tail this replaces encrypted one 16-byte block per iteration with
 * a serial AES-NI chain (~14 dependent rounds at ~4 cycles each) plus a
 * counter increment between blocks, so a 1008-byte tail cost ~63 * 56 cycles
 * and dominated short buffers (8 KiB: 0.126 -> 0.402 cpb).
 *
 * Large tails run as one 16-way pass (rem >= 768), which costs about a single
 * main-loop iteration regardless of `rem`.  Smaller tails run in 512-byte
 * (8-way) and 256-byte (4-way) steps; the sub-256-byte remainder uses a masked
 * 4-way, or a masked 1-way below 64 bytes.  A per-register mask array makes
 * gcc emit a specialised dispatch tree for the mask arithmetic, so only the
 * final step is masked and the full steps use plain loads/stores.
 *
 * Returns 0 when the low 32 counter bits would wrap inside the tail, in which
 * case the caller must use the scalar tail so the carry stays exact.
 */
static int ctr_tail_masked(uint8_t *out,
                           const uint8_t *in,
                           size_t rem, uint8_t ctr[16],
                           const uint8_t *rk,
                           unsigned rounds,
                           const __m512i bs)
{
    uint32_t c32 = aead_load_be32(ctr + 12);
    size_t off = 0u;

    if ((uint64_t)c32 + (AEAD_VAES512_REGS * 4u - 1u) > 0xffffffffu) {
        return 0;
    }
    if (rem >= 768u) {
        /* One 16-way pass: the sixteen AES blocks run in parallel, so the
         * tail costs about one main-loop iteration regardless of `rem`. */
        size_t full = rem >> 6;
        size_t part = rem & 63u;
        uint8_t pbuf[64];
        __m512i base;
        __m512i v[AEAD_VAES512_REGS];
        unsigned i;

        _mm512_storeu_si512((void *)pbuf, _mm512_setzero_si512());
        if (part != 0u) {
            memcpy(pbuf, in + 64u * full, part);
        }
        base = _mm512_broadcast_i32x4(_mm_shuffle_epi8(
            _mm_loadu_si128((const __m128i *)(const void *)ctr),
            _mm_setr_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 15, 14, 13,
                          12)));
        v[0]  = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(0)),  bs);
        v[1]  = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(1)),  bs);
        v[2]  = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(2)),  bs);
        v[3]  = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(3)),  bs);
        v[4]  = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(4)),  bs);
        v[5]  = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(5)),  bs);
        v[6]  = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(6)),  bs);
        v[7]  = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(7)),  bs);
        v[8]  = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(8)),  bs);
        v[9]  = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(9)),  bs);
        v[10] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(10)), bs);
        v[11] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(11)), bs);
        v[12] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(12)), bs);
        v[13] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(13)), bs);
        v[14] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(14)), bs);
        v[15] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(15)), bs);
        vaes16_encrypt(v, rk, rounds);
        for (i = 0u; i < AEAD_VAES512_REGS; i++) {
            if ((size_t)i < full) {
                __m512i p = _mm512_loadu_si512(
                    (const void *)(in + 64u * (size_t)i));

                _mm512_storeu_si512((void *)(out + 64u * (size_t)i),
                                    _mm512_xor_si512(p, v[i]));
            }
        }
        if (part != 0u) {
            __m512i p = _mm512_loadu_si512((const void *)pbuf);

            _mm512_storeu_si512((void *)pbuf,
                                _mm512_xor_si512(p, v[full]));
            memcpy(out + 64u * full, pbuf, part);
        }
        ctr_add_be(ctr, (rem + 15u) / 16u);
        return 1;
    }
    while (rem - off >= 512u) {
        __m512i v[8];
        __m512i base = _mm512_broadcast_i32x4(_mm_shuffle_epi8(
            _mm_loadu_si128((const __m128i *)(const void *)ctr),
            _mm_setr_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 15, 14, 13, 12)));
        unsigned j;

        v[0] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(0)), bs);
        v[1] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(1)), bs);
        v[2] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(2)), bs);
        v[3] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(3)), bs);
        v[4] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(4)), bs);
        v[5] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(5)), bs);
        v[6] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(6)), bs);
        v[7] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(7)), bs);
        vaes8_encrypt(v, rk, rounds);
        for (j = 0u; j < 8u; j++) {
            __m512i p = _mm512_loadu_si512(
                (const void *)(in + off + 64u * (size_t)j));

            _mm512_storeu_si512((void *)(out + off + 64u * (size_t)j),
                                _mm512_xor_si512(p, v[j]));
        }
        ctr_add_be(ctr, 32u);
        off += 512u;
    }
    while (rem - off >= 256u) {
        __m512i v[4];
        __m512i base = _mm512_broadcast_i32x4(_mm_shuffle_epi8(
            _mm_loadu_si128((const __m128i *)(const void *)ctr),
            _mm_setr_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 15, 14, 13, 12)));
        unsigned j;

        v[0] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(0)), bs);
        v[1] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(1)), bs);
        v[2] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(2)), bs);
        v[3] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(3)), bs);
        vaes4_encrypt(v, rk, rounds);
        for (j = 0u; j < 4u; j++) {
            __m512i p = _mm512_loadu_si512(
                (const void *)(in + off + 64u * (size_t)j));

            _mm512_storeu_si512((void *)(out + off + 64u * (size_t)j),
                                _mm512_xor_si512(p, v[j]));
        }
        ctr_add_be(ctr, 16u);
        off += 256u;
    }
    if (rem > off) {
        size_t r = rem - off;
        __m512i base = _mm512_broadcast_i32x4(_mm_shuffle_epi8(
            _mm_loadu_si128((const __m128i *)(const void *)ctr),
            _mm_setr_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 15, 14, 13, 12)));

        if (r < 64u) {
            __m512i v = _mm512_shuffle_epi8(
                _mm512_add_epi32(base, CTR_OFF(0)), bs);
            __mmask64 m = (r == 64u) ? (__mmask64)~0ULL
                                     : (((__mmask64)1 << r) - 1ULL);
            __m512i p = _mm512_maskz_loadu_epi8(
                m, (const void *)(in + off));

            vaes1_encrypt(&v, rk, rounds);
            _mm512_mask_storeu_epi8((void *)(out + off), m,
                                    _mm512_xor_si512(p, v));
        } else {
            __m512i v[4];
            __mmask64 m[4];
            unsigned j;

            v[0] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(0)), bs);
            v[1] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(1)), bs);
            v[2] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(2)), bs);
            v[3] = _mm512_shuffle_epi8(_mm512_add_epi32(base, CTR_OFF(3)), bs);
            vaes4_encrypt(v, rk, rounds);
            for (j = 0u; j < 4u; j++) {
                size_t start = 64u * (size_t)j;
                size_t c = (start < r) ? (r - start) : 0u;
                __m512i p;

                if (c > 64u) {
                    c = 64u;
                }
                m[j] = (c == 64u) ? (__mmask64)~0ULL
                                  : ((c == 0u) ? (__mmask64)0ULL
                                               : (((__mmask64)1 << c) - 1ULL));
                p = _mm512_maskz_loadu_epi8(
                    m[j], (const void *)(in + off + 64u * (size_t)j));
                _mm512_mask_storeu_epi8((void *)(out + off + 64u * (size_t)j),
                                        m[j], _mm512_xor_si512(p, v[j]));
            }
        }
        ctr_add_be(ctr, (r + 15u) / 16u);
    }
    return 1;
}

void aead_avx512_ctr(uint8_t *out, const uint8_t *in, size_t len,
                     uint8_t ctr[16], const uint8_t *rk, unsigned rounds)
{
    size_t off = ctr_main_avx512(out, in, len, ctr, rk, rounds);

    /*
     * Remainder: vectorised tail (see ctr_tail_masked).  Falls through to the
     * scalar loop only when the low 32 counter bits would wrap inside the tail
     * (the vectorised path cannot represent that carry exactly).
     */
    if (off < len && ctr_tail_masked(out + off, in + off, len - off, ctr, rk,
                                     rounds, ctr_bswap512())) {
        off = len;
    }

    while (off < len) {
        uint8_t ks[16];
        size_t n = len - off;
        size_t i;

        if (n > 16u) {
            n = 16u;
        }
        aead_avx512_encrypt_block(ks, ctr, rk, rounds);
        for (i = 0u; i < n; i++) {
            out[off + i] = (uint8_t)(in[off + i] ^ ks[i]);
        }
        aead_aes_inc_ctr(ctr);
        off += 16u;
    }
}

/* ------------------------------------------------------------------ */
/* CBC                                                                 */
/* ------------------------------------------------------------------ */

void aead_avx512_cbc_encrypt(uint8_t *out, const uint8_t *in, size_t len,
                             uint8_t iv[16], const uint8_t *rk,
                             unsigned rounds)
{
    __m128i chain = _mm_loadu_si128((const __m128i *)(const void *)iv);
    size_t off;

    for (off = 0u; off + 16u <= len; off += 16u) {
        __m128i b = _mm_xor_si128(
            _mm_loadu_si128((const __m128i *)(const void *)(in + off)), chain);
        unsigned r;

        b = _mm_xor_si128(
            b, _mm_loadu_si128((const __m128i *)(const void *)rk));
        for (r = 1u; r < rounds; r++) {
            b = _mm_aesenc_si128(b, _mm_loadu_si128(
                (const __m128i *)(const void *)(rk + 16u * r)));
        }
        chain = _mm_aesenclast_si128(b, _mm_loadu_si128(
            (const __m128i *)(const void *)(rk + 16u * rounds)));
        _mm_storeu_si128((__m128i *)(void *)(out + off), chain);
    }
    _mm_storeu_si128((__m128i *)(void *)iv, chain);
    aead_secure_zero(&chain, sizeof(chain));
}

void aead_avx512_cbc_decrypt(uint8_t *out, const uint8_t *in, size_t len,
                             uint8_t iv[16], const uint8_t *rk,
                             unsigned rounds)
{
    __m128i chain = _mm_loadu_si128((const __m128i *)(const void *)iv);
    __m128i dk0 = _mm_loadu_si128(
        (const __m128i *)(const void *)(rk + 16u * rounds));
    size_t off = 0u;
    unsigned r;

    while (off + 256u <= len) {
        __m512i v[4];
        __m512i prev[4];
        unsigned j;

        for (j = 0u; j < 4u; j++) {
            v[j] = _mm512_loadu_si512(
                (const void *)(in + off + 64u * j));
        }
        /* prev[j] lane l must be ciphertext block (4j + l - 1); lane 0 of
         * prev[0] is the chaining value. */
        prev[0] = _mm512_alignr_epi32(v[0], _mm512_broadcast_i32x4(chain), 12);
        prev[1] = _mm512_alignr_epi32(v[1], v[0], 12);
        prev[2] = _mm512_alignr_epi32(v[2], v[1], 12);
        prev[3] = _mm512_alignr_epi32(v[3], v[2], 12);

        for (j = 0u; j < 4u; j++) {
            v[j] = _mm512_xor_si512(v[j], _mm512_broadcast_i32x4(dk0));
        }
        for (r = rounds; r > 1u; r--) {
            __m512i k = _mm512_broadcast_i32x4(_mm_aesimc_si128(
                _mm_loadu_si128((const __m128i *)(const void *)
                                (rk + 16u * (r - 1u)))));

            for (j = 0u; j < 4u; j++) {
                v[j] = _mm512_aesdec_epi128(v[j], k);
            }
        }
        {
            __m512i k = _mm512_broadcast_i32x4(
                _mm_loadu_si128((const __m128i *)(const void *)rk));

            for (j = 0u; j < 4u; j++) {
                v[j] = _mm512_aesdeclast_epi128(v[j], k);
                _mm512_storeu_si512((void *)(out + off + 64u * j),
                                    _mm512_xor_si512(v[j], prev[j]));
            }
        }
        /* The chaining value is the last CIPHERTEXT block; v[] now holds
         * plaintext, so reload the 16 bytes from the input (a 64-byte load at
         * offset 240 would read past the chunk). */
        chain = _mm_loadu_si128(
            (const __m128i *)(const void *)(in + off + 240u));
        off += 256u;
    }

    while (off + 16u <= len) {
        __m128i c = _mm_loadu_si128(
            (const __m128i *)(const void *)(in + off));
        __m128i b = _mm_xor_si128(c, dk0);

        for (r = rounds; r > 1u; r--) {
            b = _mm_aesdec_si128(b, _mm_aesimc_si128(_mm_loadu_si128(
                (const __m128i *)(const void *)(rk + 16u * (r - 1u)))));
        }
        b = _mm_aesdeclast_si128(
            b, _mm_loadu_si128((const __m128i *)(const void *)rk));
        _mm_storeu_si128((__m128i *)(void *)(out + off),
                         _mm_xor_si128(b, chain));
        chain = c;
        off += 16u;
    }

    _mm_storeu_si128((__m128i *)(void *)iv, chain);
    aead_secure_zero(&chain, sizeof(chain));
}
