/*
 * ghash_vpclmul.c -- GHASH with VPCLMULQDQ on 512-bit registers.
 *
 * Thirty-two blocks (512 bytes) per iteration: eight zmm ciphertext registers,
 * eight zmm registers of precomputed H powers, and ONE reduction per 512 bytes.
 *
 * **Group width is the lever, and it is the reduction that matters.** GHASH is
 * a serial chain X_{i+1} = (X_i ^ B_i) * H, so each group must wait for the
 * previous group's reduction before its CLMULs can start.  A wider group
 * amortises that reduction over more bytes.  Measured on this host over 64 KiB,
 * interleaved in one process so frequency drift cannot decide:
 *
 *   group    reduction frequency   cpb
 *   16 blk   per 256 bytes         0.1438
 *   32 blk   per 512 bytes         0.1106   (1.30x faster)
 *   64 blk   per 1024 bytes        0.1160   (1.24x faster)
 *
 * 64 blocks is slower than 32 because it needs 16 live power registers, which
 * pushes the loop past the 32 architectural zmm registers and spills.  32 is the
 * sweet spot.
 *
 * **Register layout matters as much as width.** The 16-block table is built in
 * its own inner scope, *after* the main loop, so the compiler does not keep both
 * tables live across the hot loop.  Building both up front measured 0.139
 * against 0.111 for this arrangement.
 *
 * The multiply, the accumulator and the reduction live in
 * aead_ghash_vp_internal.h so that the fused AES-GCM kernel (gcm_vaes512.c)
 * shares one authoritative copy instead of a second implementation that could
 * drift.
 *
 * The reflected-domain construction follows the standard "reverse the bytes,
 * multiply in the reversed basis, reduce with c = x^-128 mod f" approach.  The
 * two traps are (a) the mask for the byte reverse must be the same one used to
 * build the H powers, and (b) the accumulator must be injected into lane 0
 * *after* the data is reversed, never before, or X gets byte-reversed twice.
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_x86_internal.h"
#include "aead_ghash_vp_internal.h"

#include <immintrin.h>

#include <stddef.h>
#include <stdint.h>

void aead_ghash_vpclmul(uint8_t acc[16], const uint8_t *h, const uint8_t *data,
                        size_t len)
{
    aead_gv_powers32 pw32;
    __m128i x;
    size_t off = 0u;

    aead_gv_powers32_init(&pw32, h);
    x = aead_gv_rev128(
        _mm_loadu_si128((const __m128i *)(const void *)acc));

    /* Thirty-two blocks per iteration: (X^B0)*H^32 ^ ... ^ B31*H. */
    while (off + 512u <= len) {
        x = aead_gv_fold32(&pw32, x,
                           aead_gv_rev512(_mm512_loadu_si512(
                               (const void *)(data + off))),
                           aead_gv_rev512(_mm512_loadu_si512(
                               (const void *)(data + off + 64u))),
                           aead_gv_rev512(_mm512_loadu_si512(
                               (const void *)(data + off + 128u))),
                           aead_gv_rev512(_mm512_loadu_si512(
                               (const void *)(data + off + 192u))),
                           aead_gv_rev512(_mm512_loadu_si512(
                               (const void *)(data + off + 256u))),
                           aead_gv_rev512(_mm512_loadu_si512(
                               (const void *)(data + off + 320u))),
                           aead_gv_rev512(_mm512_loadu_si512(
                               (const void *)(data + off + 384u))),
                           aead_gv_rev512(_mm512_loadu_si512(
                               (const void *)(data + off + 448u))));
        off += 512u;
    }

    /*
     * Tail.  The 16-block table is built here, in its own scope, so the compiler
     * can drop the 32-block table's registers first: keeping both alive across
     * the main loop cost 26% (0.139 vs 0.111 cpb).
     *
     * The partial-block case must stay OUTSIDE this guard.  An earlier version
     * put the whole tail behind `if (off + 16u <= len)`, which silently skipped
     * every input shorter than one block (len 1..15 returned the input
     * accumulator unchanged).  tests/x86 caught it as 6 failures in
     * x86_ghash_matches_soft.
     */
    if (off < len) {
        aead_gv_powers pw;

        aead_gv_powers_init(&pw, h);

        /* Sixteen blocks, one reduction. */
        while (off + 256u <= len) {
            x = aead_gv_fold16(&pw, x,
                               aead_gv_rev512(_mm512_loadu_si512(
                                   (const void *)(data + off))),
                               aead_gv_rev512(_mm512_loadu_si512(
                                   (const void *)(data + off + 64u))),
                               aead_gv_rev512(_mm512_loadu_si512(
                                   (const void *)(data + off + 128u))),
                               aead_gv_rev512(_mm512_loadu_si512(
                                   (const void *)(data + off + 192u))));
            off += 256u;
        }

        /* Eight blocks, one reduction. */
        while (off + 128u <= len) {
            x = aead_gv_fold8(&pw, x,
                              aead_gv_rev512(_mm512_loadu_si512(
                                  (const void *)(data + off))),
                              aead_gv_rev512(_mm512_loadu_si512(
                                  (const void *)(data + off + 64u))));
            off += 128u;
        }

        /* Single blocks. */
        while (off + 16u <= len) {
            x = aead_gv_fold1(&pw, x, data + off);
            off += 16u;
        }

        /* A trailing partial block is zero-padded, exactly like the portable
         * kernel (SP 800-38D defines GHASH over the zero-padded block). */
        if (off < len) {
            uint8_t last[16];
            size_t n = len - off;
            size_t k;

            for (k = 0u; k < 16u; k++) {
                last[k] = 0u;
            }
            for (k = 0u; k < n; k++) {
                last[k] = data[off + k];
            }
            x = aead_gv_fold1(&pw, x, last);
        }
    }

    _mm_storeu_si128((__m128i *)(void *)acc, aead_gv_rev128(x));
}
