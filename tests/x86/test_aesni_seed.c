/*
 * test_aesni_seed.c -- KAT, parity and dispatch tests for the AES-NI SEED
 * kernel.
 *
 * The kernel is reached through the PUBLIC SEED entry points, so this file is
 * compiled WITHOUT ISA flags: it cannot itself execute an AES instruction the
 * CPU lacks, and it proves the accelerated path is byte-identical to the
 * portable kernel rather than merely self-consistent.
 *
 * Three things are checked that a single-block KAT cannot see:
 *   - the byteslice transpose (register j must hold byte j of all blocks),
 *   - the 16-block group handling, including the exact group boundary and the
 *     remainder that falls back to the portable kernel,
 *   - that every byte position sees all 256 values with NON-BROADCAST data,
 *     so a cross-lane defect cannot hide behind a repeated block.
 *
 * Copyright waived (CC0-1.0).
 */
#include "runner.h"
#include "hexio.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_x86_internal.h"

#include <aead/aead_cpu.h>
#include <aead/aead_seed.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Vectors (RFC 4269 Appendix B.1 - B.4)                               */
/* ------------------------------------------------------------------ */

static const char *const g_kat[4][3] = {
    { "00000000000000000000000000000000", "000102030405060708090a0b0c0d0e0f",
      "5ebac6e0054e166819aff1cc6d346cdb" },
    { "000102030405060708090a0b0c0d0e0f", "00000000000000000000000000000000",
      "c11f22f20140505084483597e4370f43" },
    { "4706480851e61be85d74bfb3fd956185", "83a2f8a288641fb9a4e9a5cc2f131c7d",
      "ee54d13ebcae706d226bc3142cd40d4a" },
    { "28dbc3bc49ffd87dcfa509b11d422be7", "b41e6be2eba84a148e2eed84593c5ec7",
      "9b9b7bfcd1813cb95d0b3618f40f5122" }
};

static size_t decode(const char *hex, uint8_t *buf, size_t cap)
{
    size_t n = 0u;

    if (hex == NULL || hex[0] == '\0') {
        return 0u;
    }
    if (aead_hex_decode(hex, buf, cap, &n) != 0) {
        return (size_t)-1;
    }
    return n;
}

/* ------------------------------------------------------------------ */
/* KATs                                                                 */
/* ------------------------------------------------------------------ */

AEAD_TEST(seed_aesni_rfc4269_kat)
{
    unsigned v;

    for (v = 0u; v < 4u; v++) {
        uint8_t key[16];
        uint8_t pt[16];
        uint8_t want[16];
        uint8_t got[16];
        aead_seed_key k;

        AEAD_CHECK(decode(g_kat[v][0], key, sizeof(key)) == 16u);
        AEAD_CHECK(decode(g_kat[v][1], pt, sizeof(pt)) == 16u);
        AEAD_CHECK(decode(g_kat[v][2], want, sizeof(want)) == 16u);
        AEAD_CHECK(aead_seed_init(&k, key, sizeof(key)) == AEAD_OK);

        /* single block: portable kernel */
        AEAD_CHECK(aead_seed_encrypt_block(&k, pt, got) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(got, want, 16u);

        /* sixteen blocks: accelerated kernel (the same first block repeats) */
        {
            uint8_t in[256];
            uint8_t out[256];
            unsigned i;

            for (i = 0u; i < 16u; i++) {
                memcpy(in + 16u * i, pt, 16u);
            }
            AEAD_CHECK(aead_seed_encrypt_blocks(&k, in, out, 16u) == AEAD_OK);
            AEAD_CHECK_EQ_MEM(out, want, 16u);

            /* decrypt through the accelerated path as well */
            AEAD_CHECK(aead_seed_decrypt_blocks(&k, out, in, 16u) == AEAD_OK);
            AEAD_CHECK_EQ_MEM(in, pt, 16u);
        }
        aead_seed_clear(&k);
    }
}

/* ------------------------------------------------------------------ */
/* Bulk parity against the portable kernel (non-broadcast)             */
/* ------------------------------------------------------------------ */

#define SEED_MAX_BLOCKS 128u

AEAD_TEST(seed_aesni_bulk_matches_soft)
{
    static const size_t counts[10] = {
        15u, 16u, 17u, 31u, 32u, 33u, 47u, 48u, 64u, 128u
    };
    aead_prng prng;
    unsigned c;

    aead_prng_seed(&prng, 0x5EED0A1Au);

    for (c = 0u; c < sizeof(counts) / sizeof(counts[0]); c++) {
        size_t nb = counts[c];
        uint8_t key[16];
        uint8_t in[SEED_MAX_BLOCKS * 16u];
        uint8_t accel[SEED_MAX_BLOCKS * 16u];
        uint8_t soft[SEED_MAX_BLOCKS * 16u];
        uint8_t back[SEED_MAX_BLOCKS * 16u];
        size_t i;
        aead_seed_key k;

        aead_prng_bytes(&prng, key, sizeof(key));
        aead_prng_bytes(&prng, in, nb * 16u);

        AEAD_CHECK(aead_seed_init(&k, key, sizeof(key)) == AEAD_OK);

        for (i = 0u; i < nb; i++) {
            AEAD_CHECK(aead_seed_encrypt_block(&k, in + 16u * i,
                                               soft + 16u * i) == AEAD_OK);
        }
        AEAD_CHECK(aead_seed_encrypt_blocks(&k, in, accel, nb) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(accel, soft, nb * 16u);

        memset(back, 0, sizeof(back));
        AEAD_CHECK(aead_seed_decrypt_blocks(&k, soft, back, nb) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, in, nb * 16u);

        /* in place must match out of place */
        {
            uint8_t inplace[SEED_MAX_BLOCKS * 16u];

            memcpy(inplace, in, nb * 16u);
            AEAD_CHECK(aead_seed_encrypt_blocks(&k, inplace, inplace, nb)
                       == AEAD_OK);
            AEAD_CHECK_EQ_MEM(inplace, soft, nb * 16u);
        }
        aead_seed_clear(&k);
    }
}

/* ------------------------------------------------------------------ */
/* Non-broadcast lane coverage: every block byte position must see all */
/* 256 values, sixteen different values per group.                    */
/* ------------------------------------------------------------------ */

AEAD_TEST(seed_aesni_exhaustive_lanes)
{
    aead_prng prng;
    unsigned lane;
    unsigned base;
    uint8_t key[16];
    aead_seed_key k;

    aead_prng_seed(&prng, 0xC0FFEEu);
    aead_prng_bytes(&prng, key, sizeof(key));
    AEAD_CHECK(aead_seed_init(&k, key, sizeof(key)) == AEAD_OK);

    for (lane = 0u; lane < 16u; lane++) {
        for (base = 0u; base < 256u; base += 16u) {
            uint8_t in[256];
            uint8_t soft[256];
            uint8_t accel[256];
            unsigned b;

            aead_prng_bytes(&prng, in, sizeof(in));
            for (b = 0u; b < 16u; b++) {
                in[16u * b + lane] = (uint8_t)(base + b);
            }
            for (b = 0u; b < 16u; b++) {
                AEAD_CHECK(aead_seed_encrypt_block(&k, in + 16u * b,
                                                   soft + 16u * b) == AEAD_OK);
            }
            AEAD_CHECK(aead_seed_encrypt_blocks(&k, in, accel, 16u) == AEAD_OK);
            AEAD_CHECK_EQ_MEM(accel, soft, sizeof(soft));
        }
    }
    aead_seed_clear(&k);
}

/* ------------------------------------------------------------------ */
/* Scalar G / key schedule agree with the portable forms              */
/* ------------------------------------------------------------------ */

AEAD_TEST(seed_aesni_scalar_helpers)
{
    uint8_t key[16];
    uint32_t r_soft[32];
    uint32_t r_aesni[32];
    unsigned i;

    if (!aead_seed_aesni_ok()) {
        return;
    }

    for (i = 0u; i < 256u; i++) {
        AEAD_CHECK_MSG(aead_seed_g_aesni((uint32_t)i) == aead_seed_g_soft((uint32_t)i),
                       "aead_seed_g_aesni");
    }
    for (i = 0u; i < 256u; i++) {
        uint32_t x = (uint32_t)(i * 2654435761u + 0x1234567u);
        AEAD_CHECK_MSG(aead_seed_g_aesni(x) == aead_seed_g_soft(x),
                       "aead_seed_g_aesni random");
    }

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 31u + 7u);
    }
    aead_seed_expand_key_soft(r_soft, key);
    aead_seed_expand_key_aesni(r_aesni, key);
    AEAD_CHECK_EQ_MEM(r_aesni, r_soft, sizeof(r_soft));
}

/* ------------------------------------------------------------------ */
/* Slot publication and force honour                                  */
/* ------------------------------------------------------------------ */

AEAD_TEST(seed_aesni_slot_published)
{
    const aead_backend_ops *soft_ops = aead_ops_for(AEAD_BACKEND_SOFT);
    unsigned b;

    AEAD_CHECK(aead_seed_aesni_ok() == (aead_cpu_has(AEAD_CPU_AESNI) != 0));
    AEAD_CHECK(soft_ops->seed_blocks == NULL);

    for (b = (unsigned)AEAD_BACKEND_AESNI; b < (unsigned)AEAD_BACKEND_COUNT; b++) {
        const aead_backend_ops *ops;

        if (!aead_backend_compiled((aead_backend)b)) {
            continue;
        }
        ops = aead_ops_for((aead_backend)b);
        AEAD_CHECK(ops->seed_blocks != NULL);
    }
}

AEAD_TEST(seed_aesni_force_soft)
{
    aead_prng prng;
    uint8_t key[16];
    uint8_t in[16u * 64u];
    uint8_t out[16u * 64u];
    uint64_t before[AEAD_BACKEND_COUNT];
    uint64_t after[AEAD_BACKEND_COUNT];
    const uint64_t *now;
    aead_seed_key k;
    unsigned b;
    int x86_used = 0;

    aead_prng_seed(&prng, 0x5EED5EEDu);
    aead_prng_bytes(&prng, key, sizeof(key));
    aead_prng_bytes(&prng, in, sizeof(in));
    AEAD_CHECK(aead_seed_init(&k, key, sizeof(key)) == AEAD_OK);

    now = aead_backend_use_counts();
    for (b = 0u; b < (unsigned)AEAD_BACKEND_COUNT; b++) {
        before[b] = now[b];
    }

    AEAD_CHECK(aead_backend_force(AEAD_BACKEND_SOFT) == AEAD_OK);
    AEAD_CHECK(aead_seed_encrypt_blocks(&k, in, out, 64u) == AEAD_OK);

    now = aead_backend_use_counts();
    for (b = (unsigned)AEAD_BACKEND_AESNI; b < (unsigned)AEAD_BACKEND_COUNT; b++) {
        after[b] = now[b];
        if (after[b] != before[b]) {
            x86_used = 1;
        }
    }
    AEAD_CHECK(!x86_used);

    AEAD_CHECK(aead_backend_force(AEAD_BACKEND_AUTO) == AEAD_OK);
    aead_seed_clear(&k);
}
