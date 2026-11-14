/*
 * test_des_bitsliced.c -- KAT, non-broadcast and differential tests for the
 * bitsliced DES / DES-EDE3 kernel.
 *
 * The kernel is reached through the PUBLIC DES entry points (so the test also
 * proves the dispatch wiring) and directly through aead_des_bitsliced_blocks()
 * / aead_des_ede3_bitsliced_blocks() (so the group boundary and the return
 * value are pinned).  The file is compiled WITHOUT ISA flags: the kernel lives
 * behind function pointers and the test itself cannot execute an instruction
 * the CPU lacks.
 *
 * WHY THE DATA IS NOT BROADCAST
 * -----------------------------
 * A bitsliced kernel can be wrong in a way that every lane sees the same
 * value and still passes: a lane mix-up or a bit-plane swap disappears when
 * all 128 blocks are equal.  Every differential test below fills each block
 * with independent PRNG bytes and compares all of them, so a cross-lane or
 * cross-bit defect is visible.  The KAT additionally repeats the official
 * vector across all lanes, which is the one case where broadcast data is the
 * point (it pins the authoritative ciphertext).
 *
 * VECTORS: the single-DES vectors are the NIST CAVP KAT_TDES TECB* set and the
 * EDE3 vectors are the NIST CAVP tdesmmt TECBMMT3 set, transcribed from
 * tests/soft/test_des.c (which cites the archive files).
 *
 * Copyright waived (CC0-1.0).
 */
#include "runner.h"
#include "hexio.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_x86_internal.h"

#include <aead/aead_des.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define DES_MAX_BLOCKS 8192u
#define DES_MAX_BYTES (DES_MAX_BLOCKS * (size_t)AEAD_DES_BLOCK_SIZE)

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

static int dec(const char *hex, uint8_t *out, size_t bytes)
{
    size_t n = 0u;

    if (hex == NULL || out == NULL) {
        return -1;
    }
    if (aead_hex_decode(hex, out, bytes, &n) != 0) {
        return -1;
    }
    return n == bytes ? 0 : -1;
}

static int dec_any(const char *hex, uint8_t *out, size_t cap, size_t *len)
{
    size_t n = 0u;

    if (hex == NULL || out == NULL || len == NULL) {
        return -1;
    }
    if (aead_hex_decode(hex, out, cap, &n) != 0) {
        return -1;
    }
    *len = n;
    return 0;
}

static void soft_ede3(const aead_des_ede3_key *k, int decrypt,
                      const uint8_t *in, uint8_t *out, size_t nblocks)
{
    size_t i;

    for (i = 0u; i < nblocks; i++) {
        if (decrypt != 0) {
            (void)aead_des_ede3_decrypt_block(k, in + 8u * i, out + 8u * i);
        } else {
            (void)aead_des_ede3_encrypt_block(k, in + 8u * i, out + 8u * i);
        }
    }
}

static void soft_des(const aead_des_key *k, int decrypt, const uint8_t *in,
                     uint8_t *out, size_t nblocks)
{
    size_t i;

    for (i = 0u; i < nblocks; i++) {
        if (decrypt != 0) {
            (void)aead_des_decrypt_block(k, in + 8u * i, out + 8u * i);
        } else {
            (void)aead_des_encrypt_block(k, in + 8u * i, out + 8u * i);
        }
    }
}

/* ------------------------------------------------------------------ */
/* Known answers                                                       */
/* ------------------------------------------------------------------ */

typedef struct des_kat {
    const char *key;
    const char *pt;
    const char *ct;
} des_kat;

static const des_kat g_des_kats[] = {
    { "7ca110454a1a6e57", "01a1d6d039776742", "690f5b0d9a26939b" },
    { "0131d9619dc1376e", "5cd54ca83def57da", "7a389d10354bd271" },
    { "07a1133e4a0b2686", "0248d43806f67172", "868ebb51cab4599a" },
    { "3849674c2602319e", "51454b582ddf440a", "7178876e01f19b2a" },
    { "04b915ba43feb5b6", "42fd443059577fa2", "af37fb421f8c4095" },
    { "0113b970fd34f2ce", "059b5e0851cf143a", "86a560f10ec6d85b" },
    { "1046913489980131", "0000000000000000", "88d55e54f54c97b4" },
    { "1007103489988020", "0000000000000000", "0c0cc00c83ea48fd" },
    { "10071034c8980120", "0000000000000000", "83bc8ef3a6570183" },
    { "1046103489988020", "0000000000000000", "df725dcad94ea2e9" },
    { "8001010101010101", "0000000000000000", "95a8d72813daa94d" },
    { "4001010101010101", "0000000000000000", "0eec1487dd8c26d5" },
    { "0101010101010101", "8000000000000000", "95f8a5e5dd31d900" },
    { "0123456789abcdef", "4e6f772069732074", "3fa40e8a984d4815" }
};

typedef struct des3_kat {
    const char *k1;
    const char *k2;
    const char *k3;
    const char *pt;
    const char *ct;
} des3_kat;

static const des3_kat g_ede3_kats[] = {
    { "e97c8313ba265d43", "254cbf9e8f7c2aa8", "a754d65e8ae997e3",
      "4656ed81a8bc58a9", "426a0ac26586bf6c" },
    { "866d3894b3670efe", "3754a2e50e767fcd", "3451fb6889dafeb5",
      "50eaab2a141407c47d716b703650f3a8",
      "b784aff11d715d60185d111a2910ebca" },
    { "02200483ba6df767", "5dea4073b02a1c5b", "85025423e5c4a4b5",
      "300ce0178d4d545640243b9db818904ae917195de7bb9ada",
      "8f834b37f7404e5edb32d10b175c28ac6d943b19c2598349" },
    { "2c29202c10797985", "efc252b3da378a89", "e9a7f88c98c73b1c",
      "4058771b9c808e6935650f97db27e9e69641fcc5e7bc7fa551a29f0918b669dc",
      "9438d7b8b2057a624a4071de46c986a3393da868a29647041418cb946a51d368" }
};

AEAD_TEST(des_bitsliced_single_kat)
{
    size_t v;
    static uint8_t in[DES_MAX_BYTES];
    static uint8_t got[DES_MAX_BYTES];
    static uint8_t ref[DES_MAX_BYTES];

    for (v = 0u; v < sizeof(g_des_kats) / sizeof(g_des_kats[0]); v++) {
        const des_kat *t = &g_des_kats[v];
        aead_des_key k;
        uint8_t kb[AEAD_DES_KEY_SIZE];
        uint8_t pt[AEAD_DES_BLOCK_SIZE];
        uint8_t ct[AEAD_DES_BLOCK_SIZE];
        size_t i;
        size_t done;

        AEAD_CHECK(dec(t->key, kb, sizeof(kb)) == 0);
        AEAD_CHECK(dec(t->pt, pt, sizeof(pt)) == 0);
        AEAD_CHECK(dec(t->ct, ct, sizeof(ct)) == 0);
        AEAD_CHECK_EQ_U64(aead_des_init(&k, kb, sizeof(kb)), AEAD_OK);

        /* Single block through the public (portable) entry point. */
        AEAD_CHECK_EQ_U64(aead_des_encrypt_block(&k, pt, got), AEAD_OK);
        AEAD_CHECK_EQ_MEM(got, ct, sizeof(ct));

        /* 128 blocks: the kernel path, with the vector in every lane. */
        for (i = 0u; i < 128u; i++) {
            memcpy(in + 8u * i, pt, 8u);
        }
        done = aead_des_bitsliced_blocks(got, in, 128u, k.rk, 0);
        AEAD_CHECK_EQ_U64(done, 128u);
        AEAD_CHECK_EQ_MEM(got, ct, 8u);

        /* 128 blocks with distinct data: only lane 0 is the KAT. */
        {
            aead_prng prng;

            aead_prng_seed(&prng, (uint64_t)(0xDE50000u + v));
            aead_prng_bytes(&prng, in, sizeof(in));
            memcpy(in, pt, 8u);
            soft_des(&k, 0, in, ref, 128u);
            done = aead_des_bitsliced_blocks(got, in, 128u, k.rk, 0);
            AEAD_CHECK_EQ_U64(done, 128u);
            AEAD_CHECK_EQ_MEM(got, ref, 128u * 8u);
            AEAD_CHECK_EQ_MEM(got, ct, 8u);
        }

        aead_des_clear(&k);
    }
}

AEAD_TEST(des_bitsliced_ede3_kat)
{
    size_t v;
    static uint8_t in[DES_MAX_BYTES];
    static uint8_t got[DES_MAX_BYTES];
    static uint8_t ref[DES_MAX_BYTES];

    for (v = 0u; v < sizeof(g_ede3_kats) / sizeof(g_ede3_kats[0]); v++) {
        const des3_kat *t = &g_ede3_kats[v];
        aead_des_ede3_key k;
        uint8_t kb[AEAD_DES_EDE3_KEY_SIZE];
        uint8_t pt[256];
        uint8_t ct[256];
        size_t pt_len = 0u;
        size_t ct_len = 0u;
        size_t done;

        AEAD_CHECK(dec(t->k1, kb + 0u, 8u) == 0);
        AEAD_CHECK(dec(t->k2, kb + 8u, 8u) == 0);
        AEAD_CHECK(dec(t->k3, kb + 16u, 8u) == 0);
        AEAD_CHECK(dec_any(t->pt, pt, sizeof(pt), &pt_len) == 0);
        AEAD_CHECK(dec_any(t->ct, ct, sizeof(ct), &ct_len) == 0);
        AEAD_CHECK_EQ_U64(pt_len, ct_len);
        AEAD_CHECK_EQ_U64(pt_len % 8u, 0u);
        AEAD_CHECK_EQ_U64(aead_des_ede3_init(&k, kb, sizeof(kb)), AEAD_OK);

        /* Public single-block / small ECB path (portable). */
        AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_encrypt(&k, pt, pt_len, got,
                                                   sizeof(got)), AEAD_OK);
        AEAD_CHECK_EQ_MEM(got, ct, pt_len);

        /* The kernel consumes 128-block groups.  Build a group whose first
         * pt_len/8 blocks are the KAT and whose remaining lanes are random;
         * the first blocks must still match the official ciphertext. */
        {
            aead_prng prng;

            aead_prng_seed(&prng, (uint64_t)(0xEDE30000u + v));
            aead_prng_bytes(&prng, in, sizeof(in));
            memcpy(in, pt, pt_len);
            soft_ede3(&k, 0, in, ref, 128u);
            done = aead_des_ede3_bitsliced_blocks(got, in, 128u, k.rk1,
                                                  k.rk2, k.rk3, 0);
            AEAD_CHECK_EQ_U64(done, 128u);
            AEAD_CHECK_EQ_MEM(got, ref, 128u * 8u);
            AEAD_CHECK_EQ_MEM(got, ct, pt_len);

            /* And the public bulk path must agree with the portable loop. */
            AEAD_CHECK_EQ_U64(aead_des_ede3_encrypt_blocks(&k, in, got, 128u),
                              AEAD_OK);
            AEAD_CHECK_EQ_MEM(got, ref, 128u * 8u);
        }
        aead_des_ede3_clear(&k);
    }
}

/* ------------------------------------------------------------------ */
/* Non-broadcast differential against the portable kernel              */
/* ------------------------------------------------------------------ */

AEAD_TEST(des_bitsliced_ede3_differential)
{
    static const size_t lens[] = {
        512u, 520u, 1024u, 1032u, 2040u, 2048u, 4096u, 8192u
    };
    static uint8_t in[DES_MAX_BYTES];
    static uint8_t soft[DES_MAX_BYTES];
    static uint8_t accel[DES_MAX_BYTES];
    static uint8_t back[DES_MAX_BYTES];
    aead_prng prng;
    unsigned trial;

    aead_prng_seed(&prng, 0x3de5b17cu);

    for (trial = 0u; trial < 612u; trial++) {
        size_t len;
        size_t nblocks;
        uint8_t kb[AEAD_DES_EDE3_KEY_SIZE];
        aead_des_ede3_key k;

        if (trial < 600u) {
            len = lens[trial % (sizeof(lens) / sizeof(lens[0]))];
        } else if (trial < 604u) {
            len = 65536u;
        } else {
            len = 16384u;
        }
        nblocks = len / 8u;

        aead_prng_bytes(&prng, kb, sizeof(kb));
        aead_prng_bytes(&prng, in, len);

        /* Make the non-broadcast property explicit on the first trial. */
        if (trial == 0u) {
            AEAD_CHECK(memcmp(in, in + 8u, 8u) != 0);
        }

        AEAD_CHECK_EQ_U64(aead_des_ede3_init(&k, kb, sizeof(kb)), AEAD_OK);
        soft_ede3(&k, 0, in, soft, nblocks);
        AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_encrypt(&k, in, len, accel, len),
                          AEAD_OK);
        AEAD_CHECK_EQ_MEM(accel, soft, len);

        memset(back, 0, len);
        AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_decrypt(&k, soft, len, back, len),
                          AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, in, len);

        aead_des_ede3_clear(&k);
    }
}

AEAD_TEST(des_bitsliced_direct_kernel)
{
    static const size_t counts[] = { 128u, 129u, 255u, 256u, 511u, 512u,
                                     1024u, 2048u };
    static uint8_t in[DES_MAX_BYTES];
    static uint8_t soft[DES_MAX_BYTES];
    static uint8_t got[DES_MAX_BYTES];
    aead_prng prng;
    unsigned trial;

    aead_prng_seed(&prng, 0x0ddba11u);

    for (trial = 0u; trial < 200u; trial++) {
        size_t nb = counts[trial % (sizeof(counts) / sizeof(counts[0]))];
        uint8_t kb[AEAD_DES_EDE3_KEY_SIZE];
        aead_des_ede3_key k;
        aead_des_key k1;
        size_t done;

        aead_prng_bytes(&prng, kb, sizeof(kb));
        aead_prng_bytes(&prng, in, nb * 8u);

        AEAD_CHECK_EQ_U64(aead_des_ede3_init(&k, kb, sizeof(kb)), AEAD_OK);
        soft_ede3(&k, 0, in, soft, nb);

        done = aead_des_ede3_bitsliced_blocks(got, in, nb, k.rk1, k.rk2,
                                              k.rk3, 0);
        AEAD_CHECK_EQ_U64(done, (nb / 128u) * 128u);
        AEAD_CHECK_EQ_MEM(got, soft, done * 8u);

        done = aead_des_ede3_bitsliced_blocks(got, soft, nb, k.rk1, k.rk2,
                                              k.rk3, 1);
        AEAD_CHECK_EQ_U64(done, (nb / 128u) * 128u);
        AEAD_CHECK_EQ_MEM(got, in, done * 8u);

        /* Single DES: the same 128-block kernel with one schedule. */
        AEAD_CHECK_EQ_U64(aead_des_init(&k1, kb, 8u), AEAD_OK);
        soft_des(&k1, 0, in, soft, nb);
        done = aead_des_bitsliced_blocks(got, in, nb, k1.rk, 0);
        AEAD_CHECK_EQ_U64(done, (nb / 128u) * 128u);
        AEAD_CHECK_EQ_MEM(got, soft, done * 8u);

        /* EDE2 is EDE3 with K3 = K1. */
        {
            aead_des_ede2_key k2;
            uint8_t kb2[AEAD_DES_EDE2_KEY_SIZE];

            memcpy(kb2, kb, sizeof(kb2));
            AEAD_CHECK_EQ_U64(aead_des_ede2_init(&k2, kb2, sizeof(kb2)),
                              AEAD_OK);
            for (size_t i = 0u; i < nb; i++) {
                (void)aead_des_ede2_encrypt_block(&k2, in + 8u * i,
                                                  soft + 8u * i);
            }
            done = aead_des_ede3_bitsliced_blocks(got, in, nb, k2.rk1, k2.rk2,
                                                  k2.rk1, 0);
            AEAD_CHECK_EQ_U64(done, (nb / 128u) * 128u);
            AEAD_CHECK_EQ_MEM(got, soft, done * 8u);
            aead_des_ede2_clear(&k2);
        }

        aead_des_clear(&k1);
        aead_des_ede3_clear(&k);
    }
}

/* ------------------------------------------------------------------ */
/* In-place, group boundary, slot publication and fallback             */
/* ------------------------------------------------------------------ */

AEAD_TEST(des_bitsliced_inplace)
{
    static const size_t counts[] = { 128u, 129u, 255u, 256u, 1024u };
    static uint8_t in[DES_MAX_BYTES];
    static uint8_t ref[DES_MAX_BYTES];
    static uint8_t work[DES_MAX_BYTES];
    aead_prng prng;
    unsigned trial;

    aead_prng_seed(&prng, 0x1a2b3c4du);

    for (trial = 0u; trial < sizeof(counts) / sizeof(counts[0]); trial++) {
        size_t nb = counts[trial];
        uint8_t kb[AEAD_DES_EDE3_KEY_SIZE];
        aead_des_ede3_key k;

        aead_prng_bytes(&prng, kb, sizeof(kb));
        aead_prng_bytes(&prng, in, nb * 8u);
        AEAD_CHECK_EQ_U64(aead_des_ede3_init(&k, kb, sizeof(kb)), AEAD_OK);

        soft_ede3(&k, 0, in, ref, nb);
        memcpy(work, in, nb * 8u);
        AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_encrypt(&k, work, nb * 8u, work,
                                                   nb * 8u), AEAD_OK);
        AEAD_CHECK_EQ_MEM(work, ref, nb * 8u);

        AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_decrypt(&k, work, nb * 8u, work,
                                                   nb * 8u), AEAD_OK);
        AEAD_CHECK_EQ_MEM(work, in, nb * 8u);

        aead_des_ede3_clear(&k);
    }
}

AEAD_TEST(des_bitsliced_slot_published)
{
    const aead_backend_ops *ops = aead_ops_for(aead_backend_best());
    const aead_backend_ops *soft = aead_ops_for(AEAD_BACKEND_SOFT);

    AEAD_CHECK(soft->des_blocks == NULL);
    AEAD_CHECK(soft->des_ede3_blocks == NULL);

    if (aead_backend_best() != AEAD_BACKEND_SOFT) {
        AEAD_CHECK(ops->des_blocks != NULL);
        AEAD_CHECK(ops->des_ede3_blocks != NULL);
    }
}

AEAD_TEST(des_bitsliced_force_soft_fallback)
{
    static uint8_t in[128u * 8u];
    static uint8_t soft[128u * 8u];
    static uint8_t got[128u * 8u];
    uint8_t kb[AEAD_DES_EDE3_KEY_SIZE];
    aead_des_ede3_key k;
    aead_prng prng;

    aead_prng_seed(&prng, 0x50f7fa11u);
    aead_prng_bytes(&prng, kb, sizeof(kb));
    aead_prng_bytes(&prng, in, sizeof(in));
    AEAD_CHECK_EQ_U64(aead_des_ede3_init(&k, kb, sizeof(kb)), AEAD_OK);

    AEAD_CHECK_EQ_U64(aead_backend_force(AEAD_BACKEND_SOFT), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_backend_forced(), AEAD_BACKEND_SOFT);
    AEAD_CHECK(aead_ops_for(aead_backend_forced())->des_ede3_blocks == NULL);
    soft_ede3(&k, 0, in, soft, 128u);
    AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_encrypt(&k, in, sizeof(in), got,
                                               sizeof(got)), AEAD_OK);
    AEAD_CHECK_EQ_MEM(got, soft, sizeof(soft));
    AEAD_CHECK_EQ_U64(aead_backend_force(AEAD_BACKEND_AUTO), AEAD_OK);

    aead_des_ede3_clear(&k);
}

AEAD_TEST(des_bitsliced_length_contract)
{
    static const size_t bad[] = {
        0u, 1u, 15u, 17u, 511u, 513u, 8191u, 8193u, 65535u, 65537u
    };
    static const size_t good[] = { 8u, 512u, 1024u, 8192u, 65536u };
    static uint8_t in[DES_MAX_BYTES];
    static uint8_t out[DES_MAX_BYTES];
    uint8_t kb[AEAD_DES_EDE3_KEY_SIZE];
    aead_des_ede3_key k;
    size_t i;

    memset(in, 0x5a, sizeof(in));
    memset(kb, 0x3c, sizeof(kb));
    AEAD_CHECK_EQ_U64(aead_des_ede3_init(&k, kb, sizeof(kb)), AEAD_OK);

    for (i = 0u; i < sizeof(bad) / sizeof(bad[0]); i++) {
        aead_status st = aead_des_ede3_ecb_encrypt(&k, in, bad[i], out,
                                                   sizeof(out));

        if (bad[i] == 0u) {
            AEAD_CHECK_EQ_U64(st, AEAD_ERR_INVALID_ARG);
        } else {
            AEAD_CHECK_EQ_U64(st, AEAD_ERR_INCOMPLETE_BLOCK);
        }
    }
    for (i = 0u; i < sizeof(good) / sizeof(good[0]); i++) {
        AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_encrypt(&k, in, good[i], out,
                                                   good[i]), AEAD_OK);
        if (good[i] > 8u) {
            AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_encrypt(&k, in, good[i], out,
                                                       good[i] - 1u),
                              AEAD_ERR_BUFFER_TOO_SMALL);
        }
    }

    AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_encrypt(&k, NULL, 8u, out, 8u),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_encrypt(&k, in, 8u, NULL, 8u),
                      AEAD_ERR_NULL_PTR);

    aead_des_ede3_clear(&k);
}

/* The published function pointers (not just the direct symbols) must return
 * the same bytes.  This is the only test that calls the single-DES slot, which
 * the public API cannot batch; it also exercises the per-table counting shims
 * that the test build puts in front of the kernels. */
AEAD_TEST(des_bitsliced_slot_call)
{
    const aead_backend_ops *ops = aead_ops_for(aead_backend_best());
    static uint8_t in[128u * 8u];
    static uint8_t soft[128u * 8u];
    static uint8_t got[128u * 8u];
    uint8_t kb[AEAD_DES_EDE3_KEY_SIZE];
    aead_des_key k1;
    aead_des_ede3_key k3;
    aead_prng prng;
    size_t done;

    if (ops->des_blocks == NULL || ops->des_ede3_blocks == NULL) {
        return;
    }

    aead_prng_seed(&prng, 0x51071234u);
    aead_prng_bytes(&prng, kb, sizeof(kb));
    aead_prng_bytes(&prng, in, sizeof(in));

    AEAD_CHECK_EQ_U64(aead_des_init(&k1, kb, AEAD_DES_KEY_SIZE), AEAD_OK);
    soft_des(&k1, 0, in, soft, 128u);
    done = ops->des_blocks(got, in, 128u, k1.rk, 0);
    AEAD_CHECK_EQ_U64(done, 128u);
    AEAD_CHECK_EQ_MEM(got, soft, sizeof(soft));
    aead_des_clear(&k1);

    AEAD_CHECK_EQ_U64(aead_des_ede3_init(&k3, kb, sizeof(kb)), AEAD_OK);
    soft_ede3(&k3, 0, in, soft, 128u);
    done = ops->des_ede3_blocks(got, in, 128u, k3.rk1, k3.rk2, k3.rk3, 0);
    AEAD_CHECK_EQ_U64(done, 128u);
    AEAD_CHECK_EQ_MEM(got, soft, sizeof(soft));
    aead_des_ede3_clear(&k3);
}
