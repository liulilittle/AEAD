/*
 * test_blake2b_avx2_bulk.c -- BLAKE2b 4-lane AVX2 bulk kernel vs the portable
 * single-block kernel, byte-identical chaining values for every block count.
 *
 * A single BLAKE2b stream is a serial chain, so the AVX2 kernel only wins for
 * batches of independent messages: one YMM register holds the same working
 * variable of four messages (one 64-bit lane per message), every instruction
 * runs the identical BLAKE2b operation for four messages at once.  The kernel
 * has no counter parameter: each lane's block counter starts at 0 and steps by
 * 128 per block, exactly matching aead_blake2b_blocks(h, data, nblocks, 0, 0,
 * 0) called once per independent message.
 *
 * Layout: `states` passed to the AVX2 kernel is word-major
 * (states[word * lanes + lane]); this test transposes to/from the
 * lane-major h[lane][word] used by the portable calls.
 *
 * Skips the AVX2 path when the host CPU lacks AVX2 (aead_cpu_has gate).
 *
 * Copyright waived (CC0-1.0).
 */

#include "runner.h"

#include <aead/aead_digest.h>

#include "aead_digest_internal.h"
#include "aead/aead_cpu.h"
#include "aead_x86_digest_internal.h"
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define AEAD_B2B4_LANES 4u
#define AEAD_B2B4_MAX_BLOCKS 48u

static const uint64_t iv[8] = {
    0x6a09e667f3bcc908ull, 0xbb67ae8584caa73bull,
    0x3c6ef372fe94f82bull, 0xa54ff53a5f1d36f1ull,
    0x510e527fade682d1ull, 0x9b05688c2b3e6c1full,
    0x1f83d9abfb41bd6bull, 0x5be0cd19137e2179ull
};

static uint8_t g_msg[AEAD_B2B4_LANES][AEAD_B2B4_MAX_BLOCKS * 128u];

static void fill_msgs(void)
{
    size_t l, i;

    for (l = 0u; l < AEAD_B2B4_LANES; l++) {
        for (i = 0u; i < sizeof(g_msg[l]); i++) {
            g_msg[l][i] = (uint8_t)((l * 251u + i * 167u + 29u) & 0xFFu);
        }
    }
}

/* Portable: compress each lane independently, counter starts at 0, steps 128. */
static void chain_portable(uint64_t h[AEAD_B2B4_LANES][8], size_t nblocks)
{
    size_t l, b;

    for (l = 0u; l < AEAD_B2B4_LANES; l++) {
        memcpy(h[l], iv, sizeof(h[l]));
        for (b = 0u; b < nblocks; b++) {
            uint64_t t0 = (uint64_t)b * 128u;

            aead_blake2b_compress(h[l], g_msg[l] + 128u * b, t0, 0u, 0);
        }
    }
}

/* AVX2: word-major states[w * lanes + l]; transpose to h[l][w]. */
static void chain_avx2(uint64_t h[AEAD_B2B4_LANES][8], size_t nblocks)
{
    const uint8_t *data[AEAD_B2B4_LANES] = {
        g_msg[0], g_msg[1], g_msg[2], g_msg[3]
    };
    uint64_t states[8u * AEAD_B2B4_LANES];
    size_t w, l;

    for (w = 0u; w < 8u; w++) {
        for (l = 0u; l < AEAD_B2B4_LANES; l++) {
            states[w * AEAD_B2B4_LANES + l] = iv[w];
        }
    }
    aead_blake2b_avx2_blocks(states, data, AEAD_B2B4_LANES, nblocks);
    for (w = 0u; w < 8u; w++) {
        for (l = 0u; l < AEAD_B2B4_LANES; l++) {
            h[l][w] = states[w * AEAD_B2B4_LANES + l];
        }
    }
}

AEAD_TEST(blake2b_avx2_bulk_matches_portable)
{
    static const size_t lens[] = {
        0u, 1u, 2u, 3u, 5u, 8u, 13u, 21u, 34u, 47u, 48u
    };
    size_t li;

    if (aead_cpu_has(AEAD_CPU_AVX2) == 0) {
        /* Host lacks AVX2: the AVX2 TU cannot run; nothing to assert here. */
        return;
    }
    fill_msgs();
    for (li = 0u; li < sizeof(lens) / sizeof(lens[0]); li++) {
        uint64_t hp[AEAD_B2B4_LANES][8];
        uint64_t ha[AEAD_B2B4_LANES][8];
        size_t l;

        chain_portable(hp, lens[li]);
        chain_avx2(ha, lens[li]);
        for (l = 0u; l < AEAD_B2B4_LANES; l++) {
            AEAD_CHECK_EQ_MEM(hp[l], ha[l], sizeof(hp[l]));
        }
    }
}
