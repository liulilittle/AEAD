/*
 * test_aesni_camellia.c -- KAT and parity tests for the AES-NI Camellia kernel.
 *
 * The kernel is reached through the PUBLIC Camellia entry points, so this file
 * is compiled WITHOUT ISA flags: it cannot itself execute an AES instruction
 * the CPU lacks, and it proves the accelerated path is byte-identical to the
 * portable kernel rather than merely self-consistent.
 *
 * Three things are checked that a single-block KAT cannot see:
 *   - the byteslice transpose (register j must hold byte j of all blocks),
 *   - the 16-block group handling, including the exact group boundary and the
 *     remainder that falls back to the portable kernel, and
 *   - the reversed decryption schedule, which the bulk layer derives from the
 *     stored encryption schedule before handing it to the kernel.
 *
 * Copyright waived (CC0-1.0).
 */
#include "runner.h"
#include "hexio.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_x86_internal.h"

#include <aead/aead_camellia.h>
#include <aead/aead_cpu.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Vectors (RFC 3713 Appendix A)                                       */
/* ------------------------------------------------------------------ */

static const char *const g_keys[3] = {
    "0123456789abcdeffedcba9876543210",
    "0123456789abcdeffedcba98765432100011223344556677",
    "0123456789abcdeffedcba987654321000112233445566778899aabbccddeeff"
};
static const char *const g_pt = "0123456789abcdeffedcba9876543210";
static const char *const g_ct[3] = {
    "67673138549669730857065648eabe43",
    "b4993401b3e996f84ee5cee7d79b09b9",
    "9acc237dff16d76c20ef7c919e3a7509"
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
/* KATs (RFC 3713 Appendix A)                                          */
/* ------------------------------------------------------------------ */

AEAD_TEST(camellia_aesni_rfc3713_kat)
{
    unsigned v;

    for (v = 0u; v < 3u; v++) {
        uint8_t key[32];
        uint8_t pt[16];
        uint8_t want[16];
        uint8_t got[16];
        size_t klen;
        aead_camellia_key k;

        klen = decode(g_keys[v], key, sizeof(key));
        AEAD_CHECK_MSG(klen != (size_t)-1, g_keys[v]);
        AEAD_CHECK(decode(g_pt, pt, sizeof(pt)) == 16u);
        AEAD_CHECK(decode(g_ct[v], want, sizeof(want)) == 16u);
        AEAD_CHECK(aead_camellia_init(&k, key, klen) == AEAD_OK);

        /* single block: portable kernel */
        AEAD_CHECK(aead_camellia_encrypt_block(&k, pt, got) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(got, want, 16u);

        /* sixteen blocks: accelerated kernel (the same first block repeats) */
        {
            uint8_t in[256];
            uint8_t out[256];
            unsigned i;

            for (i = 0u; i < 16u; i++) {
                memcpy(in + 16u * i, pt, 16u);
            }
            AEAD_CHECK(aead_camellia_encrypt_blocks(&k, in, out, 16u) == AEAD_OK);
            AEAD_CHECK_EQ_MEM(out, want, 16u);
            AEAD_CHECK(aead_camellia_decrypt_blocks(&k, out, in, 16u) == AEAD_OK);
            AEAD_CHECK_EQ_MEM(in, pt, 16u);
        }
        aead_camellia_clear(&k);
    }
}

/* ------------------------------------------------------------------ */
/* Bulk parity against the portable kernel                             */
/* ------------------------------------------------------------------ */

#define CAMELLIA_MAX_BLOCKS 128u

AEAD_TEST(camellia_aesni_bulk_matches_soft)
{
    static const size_t counts[10] = {
        15u, 16u, 17u, 31u, 32u, 33u, 47u, 48u, 64u, 128u
    };
    aead_prng prng;
    unsigned c;

    aead_prng_seed(&prng, 0xCAE11A0Eu);

    for (c = 0u; c < sizeof(counts) / sizeof(counts[0]); c++) {
        size_t nb = counts[c];
        unsigned ki;

        for (ki = 0u; ki < 3u; ki++) {
            uint8_t key[32];
            uint8_t in[CAMELLIA_MAX_BLOCKS * 16u];
            uint8_t accel[CAMELLIA_MAX_BLOCKS * 16u];
            uint8_t soft[CAMELLIA_MAX_BLOCKS * 16u];
            uint8_t back[CAMELLIA_MAX_BLOCKS * 16u];
            size_t i;
            aead_camellia_key k;

            aead_prng_bytes(&prng, key, 16u + 8u * ki);
            aead_prng_bytes(&prng, in, nb * 16u);

            AEAD_CHECK(aead_camellia_init(&k, key, 16u + 8u * ki) == AEAD_OK);

            for (i = 0u; i < nb; i++) {
                AEAD_CHECK(aead_camellia_encrypt_block(&k, in + 16u * i,
                                                       soft + 16u * i) == AEAD_OK);
                AEAD_CHECK(aead_camellia_decrypt_block(&k, soft + 16u * i,
                                                       back + 16u * i) == AEAD_OK);
            }
            AEAD_CHECK_EQ_MEM(back, in, nb * 16u);

            memset(accel, 0, sizeof(accel));
            AEAD_CHECK(aead_camellia_encrypt_blocks(&k, in, accel, nb) == AEAD_OK);
            AEAD_CHECK_EQ_MEM(accel, soft, nb * 16u);

            memset(back, 0, sizeof(back));
            AEAD_CHECK(aead_camellia_decrypt_blocks(&k, soft, back, nb) == AEAD_OK);
            AEAD_CHECK_EQ_MEM(back, in, nb * 16u);

            /* in place must match out of place */
            {
                uint8_t inplace[CAMELLIA_MAX_BLOCKS * 16u];

                memcpy(inplace, in, nb * 16u);
                AEAD_CHECK(aead_camellia_encrypt_blocks(&k, inplace, inplace, nb)
                           == AEAD_OK);
                AEAD_CHECK_EQ_MEM(inplace, soft, nb * 16u);
            }
            aead_camellia_clear(&k);
        }
    }
}

/* ------------------------------------------------------------------ */
/* The accelerated slot is really published and reachable              */
/* ------------------------------------------------------------------ */

AEAD_TEST(camellia_aesni_slot_published)
{
    const aead_backend_ops *ops = aead_ops_for(aead_backend_best());

    AEAD_CHECK(aead_camellia_aesni_ok() == (aead_cpu_has(AEAD_CPU_AESNI) != 0));
    if (aead_camellia_aesni_ok()) {
        AEAD_CHECK(ops->camellia_blocks != NULL);
    }
}

/* ------------------------------------------------------------------ */
/* Per-table attribution and the force hook                           */
/* ------------------------------------------------------------------ */

static void camellia_counts_snapshot(uint64_t out[AEAD_BACKEND_COUNT])
{
    const uint64_t *counts = aead_backend_use_counts();
    size_t i;

    for (i = 0u; i < (size_t)AEAD_BACKEND_COUNT; i++) {
        out[i] = counts[i];
    }
}

/*
 * The kernel is shared by every x86 table, so the counter must name the table
 * that actually dispatched.  One 16-block call moves exactly the selected
 * slot.  This is the control for the same requirement on ARIA.
 */
AEAD_TEST(camellia_aesni_counts_follow_the_dispatched_table)
{
    uint8_t key[32];
    uint8_t in[256];
    uint8_t out[256];
    uint64_t before[AEAD_BACKEND_COUNT];
    uint64_t after[AEAD_BACKEND_COUNT];
    aead_backend chosen;
    aead_camellia_key k;
    aead_prng prng;
    size_t i;
    unsigned moved = 0u;

    aead_prng_seed(&prng, 0xCAE11001u);
    aead_prng_bytes(&prng, key, sizeof(key));
    aead_prng_bytes(&prng, in, sizeof(in));

    AEAD_CHECK(aead_backend_force(AEAD_BACKEND_AUTO) == AEAD_OK);
    AEAD_CHECK(aead_camellia_init(&k, key, sizeof(key)) == AEAD_OK);

    chosen = aead_backend_best();
    if (chosen == AEAD_BACKEND_SOFT) {
        aead_camellia_clear(&k);
        return;
    }

    camellia_counts_snapshot(before);
    AEAD_CHECK(aead_camellia_encrypt_blocks(&k, in, out, 16u) == AEAD_OK);
    camellia_counts_snapshot(after);

    for (i = 0u; i < (size_t)AEAD_BACKEND_COUNT; i++) {
        uint64_t delta = after[i] - before[i];

        if (delta != 0u) {
            AEAD_CHECK_EQ_U64(delta, 1u);
            AEAD_CHECK(i == (size_t)chosen);
            moved++;
        }
    }
    AEAD_CHECK_EQ_U64((uint64_t)moved, 1u);
    aead_camellia_clear(&k);
}

/*
 * aead_backend_force() must decide which table the bulk path runs.  Under
 * force(SOFT) no accelerated counter may move; under force(AESNI) only the
 * AESNI slot may move, even when the CPU's best table is faster.
 */
AEAD_TEST(camellia_aesni_honours_forced_backend)
{
    uint8_t key[32];
    uint8_t in[256];
    uint8_t got[256];
    uint8_t soft[256];
    uint64_t before[AEAD_BACKEND_COUNT];
    uint64_t after[AEAD_BACKEND_COUNT];
    aead_camellia_key k;
    aead_prng prng;
    size_t i;

    aead_prng_seed(&prng, 0xCAE11002u);
    aead_prng_bytes(&prng, key, sizeof(key));
    aead_prng_bytes(&prng, in, sizeof(in));
    AEAD_CHECK(aead_backend_force(AEAD_BACKEND_AUTO) == AEAD_OK);
    AEAD_CHECK(aead_camellia_init(&k, key, sizeof(key)) == AEAD_OK);

    for (i = 0u; i < 16u; i++) {
        AEAD_CHECK(aead_camellia_encrypt_block(&k, in + 16u * i,
                                               soft + 16u * i) == AEAD_OK);
    }

    AEAD_CHECK(aead_backend_force(AEAD_BACKEND_SOFT) == AEAD_OK);
    camellia_counts_snapshot(before);
    AEAD_CHECK(aead_camellia_encrypt_blocks(&k, in, got, 16u) == AEAD_OK);
    camellia_counts_snapshot(after);
    AEAD_CHECK_EQ_MEM(got, soft, sizeof(soft));
    for (i = 0u; i < (size_t)AEAD_BACKEND_COUNT; i++) {
        AEAD_CHECK_EQ_U64(after[i] - before[i], 0u);
    }
    AEAD_CHECK(aead_backend_force(AEAD_BACKEND_AUTO) == AEAD_OK);

    if (aead_backend_compiled(AEAD_BACKEND_AESNI) != 0 &&
        aead_backend_available(AEAD_BACKEND_AESNI) != 0) {
        AEAD_CHECK(aead_backend_force(AEAD_BACKEND_AESNI) == AEAD_OK);
        camellia_counts_snapshot(before);
        AEAD_CHECK(aead_camellia_encrypt_blocks(&k, in, got, 16u) == AEAD_OK);
        camellia_counts_snapshot(after);
        AEAD_CHECK_EQ_MEM(got, soft, sizeof(soft));
        for (i = 0u; i < (size_t)AEAD_BACKEND_COUNT; i++) {
            uint64_t want = i == (size_t)AEAD_BACKEND_AESNI ? 1u : 0u;

            AEAD_CHECK_EQ_U64(after[i] - before[i], want);
        }
        AEAD_CHECK(aead_backend_force(AEAD_BACKEND_AUTO) == AEAD_OK);
    }
    aead_camellia_clear(&k);
}

/* ------------------------------------------------------------------ */
/* Kernel argument contract (control for the ARIA kernel)              */
/* ------------------------------------------------------------------ */

AEAD_TEST(camellia_aesni_rejects_invalid_arguments)
{
    uint8_t rk[512];
    uint8_t in[256];
    uint8_t out[256];
    aead_prng prng;

    aead_prng_seed(&prng, 0xCAE11003u);
    aead_prng_bytes(&prng, rk, sizeof(rk));
    aead_prng_bytes(&prng, in, sizeof(in));
    memset(out, 0, sizeof(out));

    AEAD_CHECK_EQ_U64(aead_camellia_aesni_blocks(out, in, 16u, rk, 0u), 0u);
    AEAD_CHECK_EQ_U64(aead_camellia_aesni_blocks(out, in, 16u, rk, 17u), 0u);

    AEAD_CHECK_EQ_U64(aead_camellia_aesni_blocks(NULL, in, 16u, rk, 18u), 0u);
    AEAD_CHECK_EQ_U64(aead_camellia_aesni_blocks(out, NULL, 16u, rk, 18u), 0u);
    AEAD_CHECK_EQ_U64(aead_camellia_aesni_blocks(out, in, 16u, NULL, 18u), 0u);

    AEAD_CHECK_EQ_U64(aead_camellia_aesni_blocks(out, in, 16u, rk, 18u), 16u);
    AEAD_CHECK_EQ_U64(aead_camellia_aesni_blocks(out, in, 16u, rk, 24u), 16u);
}
