/*
 * test_aesni_aria.c -- KAT and parity tests for the AES-NI ARIA kernel.
 *
 * The kernel is reached through the PUBLIC ARIA entry points, so this file is
 * compiled WITHOUT ISA flags: it cannot itself execute an AES instruction the
 * CPU lacks, and it proves the accelerated path is byte-identical to the
 * portable kernel rather than merely self-consistent.
 *
 * Two things are checked that a single-block KAT cannot see:
 *   - the byteslice transpose (register j must hold byte j of all blocks), and
 *   - the 16-block group handling, including the exact group boundary and the
 *     remainder that falls back to the portable kernel.
 *
 * Copyright waived (CC0-1.0).
 */
#include "runner.h"
#include "hexio.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_x86_internal.h"

#include <aead/aead_aria.h>
#include <aead/aead_cpu.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Vectors                                                             */
/* ------------------------------------------------------------------ */

static const char *const g_keys[3] = {
    "000102030405060708090a0b0c0d0e0f",
    "000102030405060708090a0b0c0d0e0f1011121314151617",
    "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f"
};
static const char *const g_pt = "00112233445566778899aabbccddeeff";
static const char *const g_ct[3] = {
    "d718fbd6ab644c739da95f3be6451778",
    "26449c1805dbe7aa25a468ce263a9e79",
    "f92bd7c79fb72e2f2b8f80c1972d24fc"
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
/* KATs (RFC 5794 Appendix A.1/A.2/A.3)                                */
/* ------------------------------------------------------------------ */

AEAD_TEST(aria_aesni_rfc5794_kat)
{
    unsigned v;

    for (v = 0u; v < 3u; v++) {
        uint8_t key[32];
        uint8_t pt[16];
        uint8_t want[16];
        uint8_t got[16];
        size_t klen;
        aead_aria_key k;

        klen = decode(g_keys[v], key, sizeof(key));
        AEAD_CHECK_MSG(klen != (size_t)-1, g_keys[v]);
        AEAD_CHECK(decode(g_pt, pt, sizeof(pt)) == 16u);
        AEAD_CHECK(decode(g_ct[v], want, sizeof(want)) == 16u);
        AEAD_CHECK(aead_aria_init(&k, key, klen) == AEAD_OK);

        /* single block: portable kernel */
        AEAD_CHECK(aead_aria_encrypt_block(&k, pt, got) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(got, want, 16u);

        /* sixteen blocks: accelerated kernel (the same first block repeats) */
        {
            uint8_t in[256];
            uint8_t out[256];
            unsigned i;

            for (i = 0u; i < 16u; i++) {
                memcpy(in + 16u * i, pt, 16u);
            }
            AEAD_CHECK(aead_aria_encrypt_blocks(&k, in, out, 16u) == AEAD_OK);
            AEAD_CHECK_EQ_MEM(out, want, 16u);
        }
        aead_aria_clear(&k);
    }
}

/* ------------------------------------------------------------------ */
/* Bulk parity against the portable kernel                             */
/* ------------------------------------------------------------------ */

#define ARIA_MAX_BLOCKS 128u

AEAD_TEST(aria_aesni_bulk_matches_soft)
{
    static const size_t counts[10] = {
        15u, 16u, 17u, 31u, 32u, 33u, 47u, 48u, 64u, 128u
    };
    aead_prng prng;
    unsigned c;

    aead_prng_seed(&prng, 0xAEAD0A1A1u);

    for (c = 0u; c < sizeof(counts) / sizeof(counts[0]); c++) {
        size_t nb = counts[c];
        unsigned ki;

        for (ki = 0u; ki < 3u; ki++) {
            uint8_t key[32];
            uint8_t in[ARIA_MAX_BLOCKS * 16u];
            uint8_t accel[ARIA_MAX_BLOCKS * 16u];
            uint8_t soft[ARIA_MAX_BLOCKS * 16u];
            uint8_t back[ARIA_MAX_BLOCKS * 16u];
            size_t i;
            aead_aria_key k;

            aead_prng_bytes(&prng, key, 16u + 8u * ki);
            aead_prng_bytes(&prng, in, nb * 16u);

            AEAD_CHECK(aead_aria_init(&k, key, 16u + 8u * ki) == AEAD_OK);

            for (i = 0u; i < nb; i++) {
                AEAD_CHECK(aead_aria_encrypt_block(&k, in + 16u * i,
                                                   soft + 16u * i) == AEAD_OK);
                AEAD_CHECK(aead_aria_decrypt_block(&k, soft + 16u * i,
                                                   back + 16u * i) == AEAD_OK);
            }
            AEAD_CHECK_EQ_MEM(back, in, nb * 16u);

            memset(accel, 0, sizeof(accel));
            AEAD_CHECK(aead_aria_encrypt_blocks(&k, in, accel, nb) == AEAD_OK);
            AEAD_CHECK_EQ_MEM(accel, soft, nb * 16u);

            memset(back, 0, sizeof(back));
            AEAD_CHECK(aead_aria_decrypt_blocks(&k, soft, back, nb) == AEAD_OK);
            AEAD_CHECK_EQ_MEM(back, in, nb * 16u);

            /* in place must match out of place */
            {
                uint8_t inplace[ARIA_MAX_BLOCKS * 16u];

                memcpy(inplace, in, nb * 16u);
                AEAD_CHECK(aead_aria_encrypt_blocks(&k, inplace, inplace, nb)
                           == AEAD_OK);
                AEAD_CHECK_EQ_MEM(inplace, soft, nb * 16u);
            }
            aead_aria_clear(&k);
        }
    }
}

/* ------------------------------------------------------------------ */
/* The accelerated slot is really published and reachable              */
/* ------------------------------------------------------------------ */

AEAD_TEST(aria_aesni_slot_published)
{
    const aead_backend_ops *ops = aead_ops_for(aead_backend_best());

    AEAD_CHECK(aead_aria_aesni_ok() == (aead_cpu_has(AEAD_CPU_AESNI) != 0));
    if (aead_aria_aesni_ok()) {
        AEAD_CHECK(ops->aria_blocks != NULL);
    }
}

/* ------------------------------------------------------------------ */
/* Per-table attribution and the force hook                           */
/* ------------------------------------------------------------------ */

static void aria_counts_snapshot(uint64_t out[AEAD_BACKEND_COUNT])
{
    const uint64_t *counts = aead_backend_use_counts();
    size_t i;

    for (i = 0u; i < (size_t)AEAD_BACKEND_COUNT; i++) {
        out[i] = counts[i];
    }
}

/*
 * A kernel shared by several tables must be counted in the slot of the table
 * that actually dispatched to it, otherwise the counters cannot answer which
 * backend did the work (aead_cpu.h).  One 16-block call must move exactly one
 * slot: the one the public path selected.
 */
AEAD_TEST(aria_aesni_counts_follow_the_dispatched_table)
{
    uint8_t key[32];
    uint8_t in[256];
    uint8_t out[256];
    uint64_t before[AEAD_BACKEND_COUNT];
    uint64_t after[AEAD_BACKEND_COUNT];
    aead_backend chosen;
    aead_aria_key k;
    aead_prng prng;
    size_t i;
    unsigned moved = 0u;

    aead_prng_seed(&prng, 0xA71A0001u);
    aead_prng_bytes(&prng, key, sizeof(key));
    aead_prng_bytes(&prng, in, sizeof(in));

    AEAD_CHECK(aead_backend_force(AEAD_BACKEND_AUTO) == AEAD_OK);
    AEAD_CHECK(aead_aria_init(&k, key, sizeof(key)) == AEAD_OK);

    chosen = aead_backend_best();
    if (chosen == AEAD_BACKEND_SOFT) {
        /* No accelerated table on this CPU: there is nothing to attribute. */
        aead_aria_clear(&k);
        return;
    }

    aria_counts_snapshot(before);
    AEAD_CHECK(aead_aria_encrypt_blocks(&k, in, out, 16u) == AEAD_OK);
    aria_counts_snapshot(after);

    for (i = 0u; i < (size_t)AEAD_BACKEND_COUNT; i++) {
        uint64_t delta = after[i] - before[i];

        if (delta != 0u) {
            AEAD_CHECK_EQ_U64(delta, 1u);
            AEAD_CHECK(i == (size_t)chosen);
            moved++;
        }
    }
    AEAD_CHECK_EQ_U64((uint64_t)moved, 1u);
    aead_aria_clear(&k);
}

/*
 * aead_backend_force() must decide which table the bulk path runs
 * (aead_cpu.h: "forces every context created afterwards to use backend").
 * Under force(SOFT) no accelerated counter may move; under force(AESNI) only
 * the AESNI slot may move, even when the CPU's best table is faster.
 */
AEAD_TEST(aria_aesni_honours_forced_backend)
{
    uint8_t key[32];
    uint8_t in[256];
    uint8_t got[256];
    uint8_t soft[256];
    uint64_t before[AEAD_BACKEND_COUNT];
    uint64_t after[AEAD_BACKEND_COUNT];
    aead_aria_key k;
    aead_prng prng;
    size_t i;

    aead_prng_seed(&prng, 0xA71A0002u);
    aead_prng_bytes(&prng, key, sizeof(key));
    aead_prng_bytes(&prng, in, sizeof(in));
    AEAD_CHECK(aead_backend_force(AEAD_BACKEND_AUTO) == AEAD_OK);
    AEAD_CHECK(aead_aria_init(&k, key, sizeof(key)) == AEAD_OK);

    for (i = 0u; i < 16u; i++) {
        AEAD_CHECK(aead_aria_encrypt_block(&k, in + 16u * i,
                                           soft + 16u * i) == AEAD_OK);
    }

    AEAD_CHECK(aead_backend_force(AEAD_BACKEND_SOFT) == AEAD_OK);
    aria_counts_snapshot(before);
    AEAD_CHECK(aead_aria_encrypt_blocks(&k, in, got, 16u) == AEAD_OK);
    aria_counts_snapshot(after);
    AEAD_CHECK_EQ_MEM(got, soft, sizeof(soft));
    for (i = 0u; i < (size_t)AEAD_BACKEND_COUNT; i++) {
        AEAD_CHECK_EQ_U64(after[i] - before[i], 0u);
    }
    AEAD_CHECK(aead_backend_force(AEAD_BACKEND_AUTO) == AEAD_OK);

    if (aead_backend_compiled(AEAD_BACKEND_AESNI) != 0 &&
        aead_backend_available(AEAD_BACKEND_AESNI) != 0) {
        AEAD_CHECK(aead_backend_force(AEAD_BACKEND_AESNI) == AEAD_OK);
        aria_counts_snapshot(before);
        AEAD_CHECK(aead_aria_encrypt_blocks(&k, in, got, 16u) == AEAD_OK);
        aria_counts_snapshot(after);
        AEAD_CHECK_EQ_MEM(got, soft, sizeof(soft));
        for (i = 0u; i < (size_t)AEAD_BACKEND_COUNT; i++) {
            uint64_t want = i == (size_t)AEAD_BACKEND_AESNI ? 1u : 0u;

            AEAD_CHECK_EQ_U64(after[i] - before[i], want);
        }
        AEAD_CHECK(aead_backend_force(AEAD_BACKEND_AUTO) == AEAD_OK);
    }
    aead_aria_clear(&k);
}

/* ------------------------------------------------------------------ */
/* Kernel argument contract                                            */
/* ------------------------------------------------------------------ */

/*
 * The kernel consumes whole 16-block groups and reports how many it took, so
 * an unusable argument list must be a no-op returning 0: the caller's portable
 * fallback is then the only code that touches the buffers.  Valid round counts
 * must still be processed, so the check cannot degenerate into a blanket
 * rejection.
 */
AEAD_TEST(aria_aesni_rejects_bad_rounds)
{
    uint8_t rk[512];
    uint8_t in[256];
    uint8_t out[256];
    aead_prng prng;

    aead_prng_seed(&prng, 0xA71A0003u);
    aead_prng_bytes(&prng, rk, sizeof(rk));
    aead_prng_bytes(&prng, in, sizeof(in));
    memset(out, 0, sizeof(out));

    AEAD_CHECK_EQ_U64(aead_aria_aesni_blocks(out, in, 16u, rk, 13u), 0u);
    AEAD_CHECK_EQ_U64(aead_aria_aesni_blocks(out, in, 16u, rk, 17u), 0u);
    AEAD_CHECK_EQ_U64(aead_aria_aesni_blocks(out, in, 16u, rk, 0u), 0u);

    AEAD_CHECK_EQ_U64(aead_aria_aesni_blocks(out, in, 16u, rk, 12u), 16u);
    AEAD_CHECK_EQ_U64(aead_aria_aesni_blocks(out, in, 16u, rk, 14u), 16u);
    AEAD_CHECK_EQ_U64(aead_aria_aesni_blocks(out, in, 16u, rk, 16u), 16u);
}

AEAD_TEST(aria_aesni_rejects_null)
{
    uint8_t rk[512];
    uint8_t in[256];
    uint8_t out[256];
    aead_prng prng;

    aead_prng_seed(&prng, 0xA71A0004u);
    aead_prng_bytes(&prng, rk, sizeof(rk));
    aead_prng_bytes(&prng, in, sizeof(in));
    memset(out, 0, sizeof(out));

    AEAD_CHECK_EQ_U64(aead_aria_aesni_blocks(NULL, in, 16u, rk, 12u), 0u);
    AEAD_CHECK_EQ_U64(aead_aria_aesni_blocks(out, NULL, 16u, rk, 12u), 0u);
    AEAD_CHECK_EQ_U64(aead_aria_aesni_blocks(out, in, 16u, NULL, 12u), 0u);
}
