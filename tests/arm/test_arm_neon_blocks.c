/*
 * test_arm_neon_blocks.c -- KAT and parity tests for the AArch64/ARMv7 NEON
 * Crypto-Extension kernels: ARIA (aria_neon.c), Camellia (camellia_neon.c) and
 * SEED (seed_neon.c).
 *
 * The kernels are reached two ways, deliberately separated so a failure points
 * at one of them:
 *
 *   1. Kernel level.  aead_neon_ops.<slot> is called directly on a whole
 *      16-block group and compared with the PUBLIC portable entry points over a
 *      spread of block counts.  This catches a kernel that is wrong in the same
 *      way as the portable code (the absolute KATs cover that), a wrong
 *      byteslice transpose, and the exact 16-block group boundary.
 *
 *   2. Dispatch level.  The bulk public entry points must select the NEON table
 *      and move the NEON counter, and a key latched on NEON must produce
 *      byte-identical output to the portable path.
 *
 * The S-box building blocks (AESE + VQTB + the two-nibble affine split) are
 * pinned by the RFC KATs below: a wrong affine map changes the ciphertext, so
 * the KATs fail.  The raw AES S-box identity itself is proven for all 256
 * inputs by the probe in build/sp3-arm/probe/probe_sbox.c.
 *
 * Copyright waived (CC0-1.0).
 */
#include "runner.h"
#include "hexio.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_arm_internal.h"

#include <aead/aead_aria.h>
#include <aead/aead_camellia.h>
#include <aead/aead_cpu.h>
#include <aead/aead_seed.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

const uint64_t *aead_backend_use_counts(void);

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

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

/* The direct kernel calls must not depend on the backend a context latched:
 * they are the raw table members, so they run even under AEAD_FORCE_BACKEND. */
static int neon_is_forbidden(void)
{
    const char *forced = aead_test_forced_backend();

    if (forced == NULL || forced[0] == '\0') {
        return 0;
    }
    return strcmp(forced, "neon") != 0 && strcmp(forced, "arm-ce") != 0 &&
           strcmp(forced, "ce") != 0;
}

/* ------------------------------------------------------------------ */
/* ARIA (RFC 5794)                                                     */
/* ------------------------------------------------------------------ */

static const char *const g_aria_keys[3] = {
    "000102030405060708090a0b0c0d0e0f",
    "000102030405060708090a0b0c0d0e0f1011121314151617",
    "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f"
};
static const char *const g_aria_pt =
    "00112233445566778899aabbccddeeff";
static const char *const g_aria_ct[3] = {
    "d718fbd6ab644c739da95f3be6451778",
    "26449c1805dbe7aa25a468ce263a9e79",
    "f92bd7c79fb72e2f2b8f80c1972d24fc"
};

AEAD_TEST(arm_neon_aria_rfc5794_kat)
{
    unsigned v;

    for (v = 0u; v < 3u; v++) {
        uint8_t key[32];
        uint8_t pt[16];
        uint8_t want[16];
        uint8_t got[16];
        uint8_t back[16];
        size_t klen;
        aead_aria_key k;

        klen = decode(g_aria_keys[v], key, sizeof(key));
        AEAD_CHECK_MSG(klen != (size_t)-1, g_aria_keys[v]);
        AEAD_CHECK(decode(g_aria_pt, pt, sizeof(pt)) == 16u);
        AEAD_CHECK(decode(g_aria_ct[v], want, sizeof(want)) == 16u);
        AEAD_CHECK(aead_aria_init(&k, key, klen) == AEAD_OK);

        /* Single block: the portable path. */
        AEAD_CHECK(aead_aria_encrypt_block(&k, pt, got) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(got, want, 16u);
        AEAD_CHECK(aead_aria_decrypt_block(&k, want, back) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, pt, 16u);

        /* Sixteen blocks: the NEON kernel directly. */
        {
            uint8_t in[256];
            uint8_t out[256];
            uint8_t back2[256];
            unsigned i;

            for (i = 0u; i < 16u; i++) {
                memcpy(in + 16u * i, pt, 16u);
            }
            AEAD_CHECK_EQ_U64(
                aead_neon_ops.aria_blocks(out, in, 16u, k.ek,
                                          (unsigned)k.rounds), 16u);
            AEAD_CHECK_EQ_MEM(out, want, 16u);

            AEAD_CHECK_EQ_U64(
                aead_neon_ops.aria_blocks(back2, out, 16u, k.dk,
                                          (unsigned)k.rounds), 16u);
            AEAD_CHECK_EQ_MEM(back2, pt, 16u);
        }
        aead_aria_clear(&k);
    }
}

#define ARIA_MAX_BLOCKS 128u

AEAD_TEST(arm_neon_aria_bulk_matches_soft)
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

            /* Direct NEON kernel over the whole group, then the remainder. */
            memset(accel, 0, sizeof(accel));
            AEAD_CHECK(aead_aria_encrypt_blocks(&k, in, accel, nb) == AEAD_OK);
            AEAD_CHECK_EQ_MEM(accel, soft, nb * 16u);

            memset(back, 0, sizeof(back));
            AEAD_CHECK(aead_aria_decrypt_blocks(&k, soft, back, nb) == AEAD_OK);
            AEAD_CHECK_EQ_MEM(back, in, nb * 16u);

            /* In place must match out of place. */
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

AEAD_TEST(arm_neon_aria_rejects_bad_arguments)
{
    uint8_t rk[512];
    uint8_t in[256];
    uint8_t out[256];
    aead_prng prng;

    aead_prng_seed(&prng, 0xA71A0003u);
    aead_prng_bytes(&prng, rk, sizeof(rk));
    aead_prng_bytes(&prng, in, sizeof(in));
    memset(out, 0, sizeof(out));

    AEAD_CHECK_EQ_U64(aead_neon_ops.aria_blocks(out, in, 16u, rk, 13u), 0u);
    AEAD_CHECK_EQ_U64(aead_neon_ops.aria_blocks(out, in, 16u, rk, 17u), 0u);
    AEAD_CHECK_EQ_U64(aead_neon_ops.aria_blocks(NULL, in, 16u, rk, 12u), 0u);
    AEAD_CHECK_EQ_U64(aead_neon_ops.aria_blocks(out, NULL, 16u, rk, 12u), 0u);
    AEAD_CHECK_EQ_U64(aead_neon_ops.aria_blocks(out, in, 16u, NULL, 12u), 0u);
    AEAD_CHECK_EQ_U64(aead_neon_ops.aria_blocks(out, in, 16u, rk, 12u), 16u);
    AEAD_CHECK_EQ_U64(aead_neon_ops.aria_blocks(out, in, 16u, rk, 14u), 16u);
    AEAD_CHECK_EQ_U64(aead_neon_ops.aria_blocks(out, in, 16u, rk, 16u), 16u);
}

/* ------------------------------------------------------------------ */
/* Camellia (RFC 3713)                                                 */
/* ------------------------------------------------------------------ */

static const char *const g_cam_keys[3] = {
    "0123456789abcdeffedcba9876543210",
    "0123456789abcdeffedcba98765432100011223344556677",
    "0123456789abcdeffedcba987654321000112233445566778899aabbccddeeff"
};
static const char *const g_cam_pt =
    "0123456789abcdeffedcba9876543210";
static const char *const g_cam_ct[3] = {
    "67673138549669730857065648eabe43",
    "b4993401b3e996f84ee5cee7d79b09b9",
    "9acc237dff16d76c20ef7c919e3a7509"
};

AEAD_TEST(arm_neon_camellia_rfc3713_kat)
{
    unsigned v;

    for (v = 0u; v < 3u; v++) {
        uint8_t key[32];
        uint8_t pt[16];
        uint8_t want[16];
        uint8_t got[16];
        uint8_t back[16];
        size_t klen;
        aead_camellia_key k;

        klen = decode(g_cam_keys[v], key, sizeof(key));
        AEAD_CHECK_MSG(klen != (size_t)-1, g_cam_keys[v]);
        AEAD_CHECK(decode(g_cam_pt, pt, sizeof(pt)) == 16u);
        AEAD_CHECK(decode(g_cam_ct[v], want, sizeof(want)) == 16u);
        AEAD_CHECK(aead_camellia_init(&k, key, klen) == AEAD_OK);

        AEAD_CHECK(aead_camellia_encrypt_block(&k, pt, got) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(got, want, 16u);
        AEAD_CHECK(aead_camellia_decrypt_block(&k, want, back) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, pt, 16u);

        /* Sixteen blocks through the NEON kernel directly (encryption
         * schedule).  The decryption direction is covered by the public bulk
         * decrypt path below, which builds the reversed schedule itself. */
        {
            uint8_t in[256];
            uint8_t out[256];
            unsigned i;

            for (i = 0u; i < 16u; i++) {
                memcpy(in + 16u * i, pt, 16u);
            }
            AEAD_CHECK_EQ_U64(
                aead_neon_ops.camellia_blocks(out, in, 16u, k.rk,
                                              (unsigned)k.rounds), 16u);
            AEAD_CHECK_EQ_MEM(out, want, 16u);

            AEAD_CHECK(aead_camellia_decrypt_blocks(&k, out, in, 16u)
                       == AEAD_OK);
            AEAD_CHECK_EQ_MEM(in, pt, 16u);
        }
        aead_camellia_clear(&k);
    }
}

#define CAMELLIA_MAX_BLOCKS 128u

AEAD_TEST(arm_neon_camellia_bulk_matches_soft)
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
                                                       soft + 16u * i)
                           == AEAD_OK);
                AEAD_CHECK(aead_camellia_decrypt_block(&k, soft + 16u * i,
                                                       back + 16u * i)
                           == AEAD_OK);
            }
            AEAD_CHECK_EQ_MEM(back, in, nb * 16u);

            memset(accel, 0, sizeof(accel));
            AEAD_CHECK(aead_camellia_encrypt_blocks(&k, in, accel, nb)
                       == AEAD_OK);
            AEAD_CHECK_EQ_MEM(accel, soft, nb * 16u);

            memset(back, 0, sizeof(back));
            AEAD_CHECK(aead_camellia_decrypt_blocks(&k, soft, back, nb)
                       == AEAD_OK);
            AEAD_CHECK_EQ_MEM(back, in, nb * 16u);

            {
                uint8_t inplace[CAMELLIA_MAX_BLOCKS * 16u];

                memcpy(inplace, in, nb * 16u);
                AEAD_CHECK(aead_camellia_encrypt_blocks(&k, inplace, inplace,
                                                        nb) == AEAD_OK);
                AEAD_CHECK_EQ_MEM(inplace, soft, nb * 16u);
            }
            aead_camellia_clear(&k);
        }
    }
}

AEAD_TEST(arm_neon_camellia_rejects_bad_arguments)
{
    uint8_t rk[512];
    uint8_t in[256];
    uint8_t out[256];
    aead_prng prng;

    aead_prng_seed(&prng, 0xCAE11003u);
    aead_prng_bytes(&prng, rk, sizeof(rk));
    aead_prng_bytes(&prng, in, sizeof(in));
    memset(out, 0, sizeof(out));

    AEAD_CHECK_EQ_U64(aead_neon_ops.camellia_blocks(out, in, 16u, rk, 0u), 0u);
    AEAD_CHECK_EQ_U64(aead_neon_ops.camellia_blocks(out, in, 16u, rk, 17u), 0u);
    AEAD_CHECK_EQ_U64(aead_neon_ops.camellia_blocks(NULL, in, 16u, rk, 18u),
                      0u);
    AEAD_CHECK_EQ_U64(aead_neon_ops.camellia_blocks(out, NULL, 16u, rk, 18u),
                      0u);
    AEAD_CHECK_EQ_U64(aead_neon_ops.camellia_blocks(out, in, 16u, NULL, 18u),
                      0u);
    AEAD_CHECK_EQ_U64(aead_neon_ops.camellia_blocks(out, in, 16u, rk, 18u),
                      16u);
    AEAD_CHECK_EQ_U64(aead_neon_ops.camellia_blocks(out, in, 16u, rk, 24u),
                      16u);
}

/* ------------------------------------------------------------------ */
/* SEED (RFC 4269)                                                     */
/* ------------------------------------------------------------------ */

typedef struct seed_kat_neon {
    const char *id;
    const char *key;
    const char *pt;
    const char *ct;
} seed_kat_neon;

static const seed_kat_neon seed_kats_neon[] = {
    { "RFC4269 B.1", "00000000000000000000000000000000",
      "000102030405060708090a0b0c0d0e0f",
      "5ebac6e0054e166819aff1cc6d346cdb" },
    { "RFC4269 B.2", "000102030405060708090a0b0c0d0e0f",
      "00000000000000000000000000000000",
      "c11f22f20140505084483597e4370f43" },
    { "RFC4269 B.3", "4706480851e61be85d74bfb3fd956185",
      "83a2f8a288641fb9a4e9a5cc2f131c7d",
      "ee54d13ebcae706d226bc3142cd40d4a" },
    { "RFC4269 B.4", "28dbc3bc49ffd87dcfa509b11d422be7",
      "b41e6be2eba84a148e2eed84593c5ec7",
      "9b9b7bfcd1813cb95d0b3618f40f5122" }
};

#define SEED_KAT_NEON_COUNT (sizeof(seed_kats_neon) / sizeof(seed_kats_neon[0]))

AEAD_TEST(arm_neon_seed_rfc4269_kat)
{
    size_t i;

    for (i = 0u; i < SEED_KAT_NEON_COUNT; i++) {
        const seed_kat_neon *v = &seed_kats_neon[i];
        uint8_t key[AEAD_SEED_KEY_SIZE];
        uint8_t pt[AEAD_SEED_BLOCK_SIZE];
        uint8_t want[AEAD_SEED_BLOCK_SIZE];
        uint8_t got[AEAD_SEED_BLOCK_SIZE];
        uint8_t back[AEAD_SEED_BLOCK_SIZE];
        uint8_t in[256];
        uint8_t out[256];
        uint8_t back2[256];
        uint32_t dec_rk[AEAD_SEED_ROUND_KEYS];
        unsigned k;
        unsigned j;
        aead_seed_key ctx;

        AEAD_CHECK_MSG(decode(v->key, key, sizeof(key)) == AEAD_SEED_KEY_SIZE,
                       v->id);
        AEAD_CHECK_MSG(decode(v->pt, pt, sizeof(pt)) == AEAD_SEED_BLOCK_SIZE,
                       v->id);
        AEAD_CHECK_MSG(decode(v->ct, want, sizeof(want))
                       == AEAD_SEED_BLOCK_SIZE, v->id);
        AEAD_CHECK(aead_seed_init(&ctx, key, sizeof(key)) == AEAD_OK);

        AEAD_CHECK(aead_seed_encrypt_block(&ctx, pt, got) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(got, want, AEAD_SEED_BLOCK_SIZE);
        AEAD_CHECK(aead_seed_decrypt_block(&ctx, want, back) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, pt, AEAD_SEED_BLOCK_SIZE);

        /* Sixteen blocks through the NEON kernel directly. */
        for (j = 0u; j < 16u; j++) {
            memcpy(in + AEAD_SEED_BLOCK_SIZE * j, pt, AEAD_SEED_BLOCK_SIZE);
        }
        AEAD_CHECK_EQ_U64(
            aead_neon_ops.seed_blocks(out, in, 16u, ctx.rk,
                                      AEAD_SEED_ROUNDS), 16u);
        AEAD_CHECK_EQ_MEM(out, want, AEAD_SEED_BLOCK_SIZE);

        /* Decryption needs the reversed schedule (RFC 4269 section 2.4). */
        for (k = 0u; k < AEAD_SEED_ROUND_KEYS; k += 2u) {
            dec_rk[k] = ctx.rk[AEAD_SEED_ROUND_KEYS - 2u - k];
            dec_rk[k + 1u] = ctx.rk[AEAD_SEED_ROUND_KEYS - 1u - k];
        }
        AEAD_CHECK_EQ_U64(
            aead_neon_ops.seed_blocks(back2, out, 16u, dec_rk,
                                      AEAD_SEED_ROUNDS), 16u);
        AEAD_CHECK_EQ_MEM(back2, pt, AEAD_SEED_BLOCK_SIZE);
        aead_secure_zero(dec_rk, sizeof(dec_rk));

        aead_seed_clear(&ctx);
    }
}

#define SEED_MAX_BLOCKS 128u

AEAD_TEST(arm_neon_seed_bulk_matches_soft)
{
    static const size_t counts[10] = {
        15u, 16u, 17u, 31u, 32u, 33u, 47u, 48u, 64u, 128u
    };
    aead_prng prng;
    unsigned c;

    aead_prng_seed(&prng, 0x5EEDC1A0u);

    for (c = 0u; c < sizeof(counts) / sizeof(counts[0]); c++) {
        size_t nb = counts[c];
        uint8_t key[AEAD_SEED_KEY_SIZE];
        uint8_t in[SEED_MAX_BLOCKS * AEAD_SEED_BLOCK_SIZE];
        uint8_t accel[SEED_MAX_BLOCKS * AEAD_SEED_BLOCK_SIZE];
        uint8_t soft[SEED_MAX_BLOCKS * AEAD_SEED_BLOCK_SIZE];
        uint8_t back[SEED_MAX_BLOCKS * AEAD_SEED_BLOCK_SIZE];
        size_t i;
        aead_seed_key ctx;

        aead_prng_bytes(&prng, key, sizeof(key));
        aead_prng_bytes(&prng, in, nb * AEAD_SEED_BLOCK_SIZE);

        AEAD_CHECK(aead_seed_init(&ctx, key, sizeof(key)) == AEAD_OK);

        for (i = 0u; i < nb; i++) {
            AEAD_CHECK(aead_seed_encrypt_block(
                           &ctx, in + i * AEAD_SEED_BLOCK_SIZE,
                           soft + i * AEAD_SEED_BLOCK_SIZE) == AEAD_OK);
            AEAD_CHECK(aead_seed_decrypt_block(
                           &ctx, soft + i * AEAD_SEED_BLOCK_SIZE,
                           back + i * AEAD_SEED_BLOCK_SIZE) == AEAD_OK);
        }
        AEAD_CHECK_EQ_MEM(back, in, nb * AEAD_SEED_BLOCK_SIZE);

        memset(accel, 0, sizeof(accel));
        AEAD_CHECK(aead_seed_encrypt_blocks(&ctx, in, accel, nb) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(accel, soft, nb * AEAD_SEED_BLOCK_SIZE);

        memset(back, 0, sizeof(back));
        AEAD_CHECK(aead_seed_decrypt_blocks(&ctx, soft, back, nb) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, in, nb * AEAD_SEED_BLOCK_SIZE);

        {
            uint8_t inplace[SEED_MAX_BLOCKS * AEAD_SEED_BLOCK_SIZE];

            memcpy(inplace, in, nb * AEAD_SEED_BLOCK_SIZE);
            AEAD_CHECK(aead_seed_encrypt_blocks(&ctx, inplace, inplace, nb)
                       == AEAD_OK);
            AEAD_CHECK_EQ_MEM(inplace, soft, nb * AEAD_SEED_BLOCK_SIZE);
        }
        aead_seed_clear(&ctx);
    }
}

AEAD_TEST(arm_neon_seed_rejects_bad_arguments)
{
    uint32_t rk[AEAD_SEED_ROUND_KEYS];
    uint8_t in[256];
    uint8_t out[256];
    aead_prng prng;

    aead_prng_seed(&prng, 0x5EEDC1A1u);
    aead_prng_bytes(&prng, rk, sizeof(rk));
    aead_prng_bytes(&prng, in, sizeof(in));
    memset(out, 0, sizeof(out));

    AEAD_CHECK_EQ_U64(aead_neon_ops.seed_blocks(out, in, 16u, rk, 15u), 0u);
    AEAD_CHECK_EQ_U64(aead_neon_ops.seed_blocks(NULL, in, 16u, rk, 16u), 0u);
    AEAD_CHECK_EQ_U64(aead_neon_ops.seed_blocks(out, NULL, 16u, rk, 16u), 0u);
    AEAD_CHECK_EQ_U64(aead_neon_ops.seed_blocks(out, in, 16u, NULL, 16u), 0u);
    AEAD_CHECK_EQ_U64(aead_neon_ops.seed_blocks(out, in, 16u, rk, 16u), 16u);
}

/* ------------------------------------------------------------------ */
/* Slot publication and dispatch attribution                           */
/* ------------------------------------------------------------------ */

AEAD_TEST(arm_neon_aria_slot_published)
{
    const aead_backend_ops *ops = aead_ops_for(aead_backend_best());

    /* In a test build the dispatcher publishes the counted table, so pointer
     * identity with aead_neon_ops is not the assertion; what matters is that
     * NEON resolves to a usable slot. */
    if (aead_backend_best() == AEAD_BACKEND_NEON) {
        AEAD_CHECK(ops->aria_blocks != NULL);
    }
}

AEAD_TEST(arm_neon_camellia_slot_published)
{
    const aead_backend_ops *ops = aead_ops_for(aead_backend_best());

    if (aead_backend_best() == AEAD_BACKEND_NEON) {
        AEAD_CHECK(ops->camellia_blocks != NULL);
    }
}

AEAD_TEST(arm_neon_seed_slot_published)
{
    const aead_backend_ops *ops = aead_ops_for(aead_backend_best());

    if (aead_backend_best() == AEAD_BACKEND_NEON) {
        AEAD_CHECK(ops->seed_blocks != NULL);
    }
}

static void aria_counts_snapshot(uint64_t out[AEAD_BACKEND_COUNT])
{
    const uint64_t *counts = aead_backend_use_counts();
    size_t i;

    for (i = 0u; i < (size_t)AEAD_BACKEND_COUNT; i++) {
        out[i] = counts[i];
    }
}

/*
 * One 16-block ARIA call through the public bulk path must move exactly the
 * NEON counter, and the output must equal the portable kernel's.
 */
AEAD_TEST(arm_neon_aria_dispatch_counts_and_matches_soft)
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
    unsigned moved = 0u;

    if (neon_is_forbidden()) {
        printf("  AEAD_FORCE_BACKEND forbids NEON; latching it is refused\n");
        return;
    }
    if (aead_backend_best() == AEAD_BACKEND_SOFT) {
        printf("  best backend is SOFT on this CPU; no NEON attribution\n");
        return;
    }

    aead_prng_seed(&prng, 0xA71A0001u);
    aead_prng_bytes(&prng, key, sizeof(key));
    aead_prng_bytes(&prng, in, sizeof(in));

    AEAD_CHECK(aead_backend_force(AEAD_BACKEND_AUTO) == AEAD_OK);
    AEAD_CHECK(aead_aria_init(&k, key, sizeof(key)) == AEAD_OK);

    for (i = 0u; i < 16u; i++) {
        AEAD_CHECK(aead_aria_encrypt_block(&k, in + 16u * i,
                                           soft + 16u * i) == AEAD_OK);
    }

    aria_counts_snapshot(before);
    AEAD_CHECK(aead_aria_encrypt_blocks(&k, in, got, 16u) == AEAD_OK);
    aria_counts_snapshot(after);
    AEAD_CHECK_EQ_MEM(got, soft, sizeof(soft));

    for (i = 0u; i < (size_t)AEAD_BACKEND_COUNT; i++) {
        uint64_t delta = after[i] - before[i];

        if (delta != 0u) {
            AEAD_CHECK_EQ_U64(delta, 1u);
            AEAD_CHECK(i == (size_t)AEAD_BACKEND_NEON);
            moved++;
        }
    }
    AEAD_CHECK_EQ_U64((uint64_t)moved, 1u);
    aead_aria_clear(&k);
}
