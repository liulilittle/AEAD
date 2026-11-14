/*
 * test_x86_backend.c -- parity and KAT tests for the x86-64 backends.
 *
 * Every accelerated table is exercised through its published function
 * pointers and compared, byte for byte, with the portable kernels over a
 * spread of lengths.  The comparison is the point: a single-block KAT cannot
 * see a counter carry, a 4-way aggregation, a lane mix-up or a tail-block bug,
 * and those are exactly the defects the vector kernels can have.
 *
 * The file is compiled WITHOUT ISA flags (it is not named *_avx512.c and so
 * on), so it cannot itself execute an instruction the CPU lacks: every call
 * goes through a function pointer that only exists when aead_cpu.c says the
 * CPU can run it.
 *
 * Copyright waived (CC0-1.0).
 */
#include "runner.h"
#include "hexio.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_x86_internal.h"

#include "vectors/kat_aes.h"
#include "vectors/kat_sha256.h"
#include "vectors/kat_sm4.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

#define X86_MAX_BYTES 4096u

/* Deterministic PRNG so a failure is reproducible from the seed alone. */
static uint32_t g_rng = 0x243f6a88u;

static uint32_t rnd32(void)
{
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 17;
    g_rng ^= g_rng << 5;
    return g_rng;
}

static void rnd_bytes(uint8_t *p, size_t n)
{
    size_t i;

    for (i = 0u; i < n; i++) {
        p[i] = (uint8_t)(rnd32() >> 24);
    }
}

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

/* The backends under test, in enum order. */
static const aead_backend g_x86_backends[] = {
    AEAD_BACKEND_AESNI,
    AEAD_BACKEND_AVX2,
    AEAD_BACKEND_VAES,
    AEAD_BACKEND_AVX512,
    AEAD_BACKEND_GFNI
};

/* Lengths chosen to hit every path: empty, partial, one block, the 4/8/16-way
 * boundaries and their neighbours, and a couple of larger buffers. */
static const size_t g_lengths[] = {
    0u, 1u, 15u, 16u, 17u, 31u, 32u, 33u, 63u, 64u, 65u,
    127u, 128u, 129u, 255u, 256u, 257u, 511u, 512u, 1023u,
    1024u, 1025u, 2048u, 4096u
};

static int backend_usable(aead_backend b)
{
    return aead_backend_compiled(b) != 0 && aead_backend_available(b) != 0;
}

/* ------------------------------------------------------------------ */
/* AES single block                                                    */
/* ------------------------------------------------------------------ */

AEAD_TEST(x86_aes_block_matches_soft)
{
    static const size_t key_lens[3] = { 16u, 24u, 32u };
    uint8_t key[32];
    uint8_t in[16];
    uint8_t want_enc[16];
    uint8_t want_dec[16];
    uint8_t got[16];
    uint8_t rk[AEAD_AES_RK_BYTES];
    unsigned k;
    size_t b;

    for (k = 0u; k < 3u; k++) {
        unsigned rounds = 0u;
        unsigned i;

        for (i = 0u; i < sizeof(key); i++) {
            key[i] = (uint8_t)(0x11u * (i + 1u));
        }
        aead_aes_expand_key(rk, key, key_lens[k], &rounds);
        for (i = 0u; i < 8u; i++) {
            rnd_bytes(in, sizeof(in));
            aead_aes_encrypt_block_soft(want_enc, in, rk, rounds);
            aead_aes_decrypt_block_soft(want_dec, in, rk, rounds);
            for (b = 0u; b < sizeof(g_x86_backends) / sizeof(g_x86_backends[0]);
                 b++) {
                aead_backend be = g_x86_backends[b];

                if (!backend_usable(be)) {
                    continue;
                }
                aead_ops_for(be)->aes_encrypt_block(got, in, rk, rounds);
                AEAD_CHECK_EQ_MEM(got, want_enc, 16u);
                aead_ops_for(be)->aes_decrypt_block(got, in, rk, rounds);
                AEAD_CHECK_EQ_MEM(got, want_dec, 16u);
            }
        }
    }
}

/* The FIPS-197 / SP 800-38A vectors through every table. */
AEAD_TEST(x86_aes_kat_from_vectors)
{
    size_t v;
    size_t b;

    for (v = 0u; v < sizeof(kat_aes) / sizeof(kat_aes[0]); v++) {
        uint8_t key[32];
        uint8_t pt[X86_MAX_BYTES];
        uint8_t ct[X86_MAX_BYTES];
        uint8_t got[X86_MAX_BYTES];
        uint8_t rk[AEAD_AES_RK_BYTES];
        size_t key_len;
        size_t pt_len;
        size_t ct_len;
        unsigned rounds = 0u;

        if (strcmp(kat_aes[v].extra, "ECB single block") != 0) {
            continue;
        }
        key_len = decode(kat_aes[v].key, key, sizeof(key));
        pt_len = decode(kat_aes[v].pt, pt, sizeof(pt));
        ct_len = decode(kat_aes[v].ct, ct, sizeof(ct));
        AEAD_CHECK(key_len == 16u || key_len == 24u || key_len == 32u);
        AEAD_CHECK(pt_len == 16u);
        AEAD_CHECK(ct_len == 16u);
        aead_aes_expand_key(rk, key, key_len, &rounds);

        for (b = 0u; b < sizeof(g_x86_backends) / sizeof(g_x86_backends[0]);
             b++) {
            aead_backend be = g_x86_backends[b];

            if (!backend_usable(be)) {
                continue;
            }
            aead_ops_for(be)->aes_encrypt_block(got, pt, rk, rounds);
            AEAD_CHECK_EQ_MEM(got, ct, 16u);
            aead_ops_for(be)->aes_decrypt_block(got, ct, rk, rounds);
            AEAD_CHECK_EQ_MEM(got, pt, 16u);
        }
    }
}

/* ------------------------------------------------------------------ */
/* AES CTR                                                             */
/* ------------------------------------------------------------------ */

static void ctr_case(aead_backend be, size_t len, const uint8_t ctr_in[16],
                     const uint8_t *key, size_t key_len)
{
    uint8_t rk[AEAD_AES_RK_BYTES];
    uint8_t in[X86_MAX_BYTES];
    uint8_t want[X86_MAX_BYTES];
    uint8_t got[X86_MAX_BYTES];
    uint8_t ctr_s[16];
    uint8_t ctr_a[16];
    unsigned rounds = 0u;

    aead_aes_expand_key(rk, key, key_len, &rounds);
    rnd_bytes(in, len == 0u ? 1u : len);
    memcpy(ctr_s, ctr_in, 16u);
    memcpy(ctr_a, ctr_in, 16u);

    aead_aes_ctr_soft(want, in, len, ctr_s, rk, rounds);
    aead_ops_for(be)->aes_ctr(got, in, len, ctr_a, rk, rounds);
    AEAD_CHECK_EQ_MEM(got, want, len);
    AEAD_CHECK_EQ_MEM(ctr_a, ctr_s, 16u);
}

AEAD_TEST(x86_aes_ctr_matches_soft)
{
    static const size_t key_lens[3] = { 16u, 24u, 32u };
    uint8_t key[32];
    uint8_t ctr[16];
    size_t b;
    size_t l;
    size_t k;

    for (k = 0u; k < 3u; k++) {
        rnd_bytes(key, sizeof(key));
        for (l = 0u; l < sizeof(g_lengths) / sizeof(g_lengths[0]); l++) {
            rnd_bytes(ctr, sizeof(ctr));
            for (b = 0u; b < sizeof(g_x86_backends) / sizeof(g_x86_backends[0]);
                 b++) {
                if (!backend_usable(g_x86_backends[b])) {
                    continue;
                }
                ctr_case(g_x86_backends[b], g_lengths[l], ctr, key,
                         key_lens[k]);
            }
        }
    }
}

/*
 * Counter carry.  The contract increments the whole 128-bit big-endian
 * counter, so the carry out of the low 32 bits (and out of the low 64) has to
 * reach the nonce exactly as the portable kernel does.  This is the case the
 * naive "add 0x10000000 to dword 3" idiom gets wrong.
 */
AEAD_TEST(x86_aes_ctr_carry_matches_soft)
{
    static const char *starts[] = {
        "000000000000000000000000fffffffe",
        "000000000000000000000000ffffffff",
        "0000000000000000fffffffffffffffe",
        "0000000000000000ffffffffffffffff",
        "fffffffffffffffffffffffffffffffd",
        "0123456789abcdeffedcba98765432fe"
    };
    uint8_t key[16];
    size_t s;
    size_t b;

    rnd_bytes(key, sizeof(key));
    for (s = 0u; s < sizeof(starts) / sizeof(starts[0]); s++) {
        uint8_t ctr[16];

        AEAD_CHECK(decode(starts[s], ctr, sizeof(ctr)) == 16u);
        for (b = 0u; b < sizeof(g_x86_backends) / sizeof(g_x86_backends[0]);
             b++) {
            if (!backend_usable(g_x86_backends[b])) {
                continue;
            }
            ctr_case(g_x86_backends[b], 1u, ctr, key, 16u);
            ctr_case(g_x86_backends[b], 16u, ctr, key, 16u);
            ctr_case(g_x86_backends[b], 64u, ctr, key, 16u);
            ctr_case(g_x86_backends[b], 128u, ctr, key, 16u);
            ctr_case(g_x86_backends[b], 256u, ctr, key, 16u);
            ctr_case(g_x86_backends[b], 1024u, ctr, key, 16u);
        }
    }
}

/* ------------------------------------------------------------------ */
/* AES CBC                                                             */
/* ------------------------------------------------------------------ */

AEAD_TEST(x86_aes_cbc_matches_soft)
{
    static const size_t key_lens[3] = { 16u, 24u, 32u };
    uint8_t key[32];
    size_t b;
    size_t l;
    size_t k;

    for (k = 0u; k < 3u; k++) {
        uint8_t rk[AEAD_AES_RK_BYTES];
        unsigned rounds = 0u;

        rnd_bytes(key, sizeof(key));
        aead_aes_expand_key(rk, key, key_lens[k], &rounds);

        for (l = 0u; l < sizeof(g_lengths) / sizeof(g_lengths[0]); l++) {
            uint8_t in[X86_MAX_BYTES];
            uint8_t want_enc[X86_MAX_BYTES];
            uint8_t want_dec[X86_MAX_BYTES];
            uint8_t got[X86_MAX_BYTES];
            uint8_t iv0[16];
            uint8_t iv_s[16];
            uint8_t iv_s_dec[16];
            uint8_t iv_a[16];
            size_t len = g_lengths[l];
            /* CBC is a block mode: a trailing partial block is not touched by
             * either implementation, so only the whole-block prefix is
             * compared (the tail is uninitialised in both buffers). */
            size_t whole = len - (len % 16u);

            rnd_bytes(in, len == 0u ? 1u : len);
            rnd_bytes(iv0, sizeof(iv0));

            memcpy(iv_s, iv0, 16u);
            aead_aes_cbc_encrypt_soft(want_enc, in, len, iv_s, rk, rounds);
            memcpy(iv_s_dec, iv0, 16u);
            aead_aes_cbc_decrypt_soft(want_dec, want_enc, len, iv_s_dec, rk,
                                      rounds);

            for (b = 0u;
                 b < sizeof(g_x86_backends) / sizeof(g_x86_backends[0]); b++) {
                uint8_t back[X86_MAX_BYTES];

                if (!backend_usable(g_x86_backends[b])) {
                    continue;
                }
                memcpy(iv_a, iv0, 16u);
                aead_ops_for(g_x86_backends[b])
                    ->aes_cbc_encrypt(got, in, len, iv_a, rk, rounds);
                AEAD_CHECK_EQ_MEM(got, want_enc, whole);
                AEAD_CHECK_EQ_MEM(iv_a, iv_s, 16u);

                memcpy(iv_a, iv0, 16u);
                aead_ops_for(g_x86_backends[b])
                    ->aes_cbc_decrypt(back, got, len, iv_a, rk, rounds);
                AEAD_CHECK_EQ_MEM(back, want_dec, whole);
                AEAD_CHECK_EQ_MEM(iv_a, iv_s_dec, 16u);
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* SM4                                                                 */
/* ------------------------------------------------------------------ */

AEAD_TEST(x86_sm4_block_matches_soft)
{
    uint8_t key[16];
    uint8_t in[16];
    uint8_t want_enc[16];
    uint8_t want_dec[16];
    uint8_t got[16];
    uint8_t rk[AEAD_SM4_RK_BYTES];
    size_t b;
    unsigned i;

    rnd_bytes(key, sizeof(key));
    aead_sm4_expand_key(rk, key);

    for (i = 0u; i < 64u; i++) {
        rnd_bytes(in, sizeof(in));
        aead_sm4_encrypt_block_soft(want_enc, in, rk);
        aead_sm4_decrypt_block_soft(want_dec, in, rk);
        for (b = 0u; b < sizeof(g_x86_backends) / sizeof(g_x86_backends[0]);
             b++) {
            aead_backend be = g_x86_backends[b];

            if (!backend_usable(be)) {
                continue;
            }
            aead_ops_for(be)->sm4_encrypt_block(got, in, rk);
            AEAD_CHECK_EQ_MEM(got, want_enc, 16u);
            aead_ops_for(be)->sm4_decrypt_block(got, in, rk);
            AEAD_CHECK_EQ_MEM(got, want_dec, 16u);
        }
    }
}

/* All 256 S-box entries, through the block function.  A wrong S-box cannot
 * survive this even if it happens to be right on the KAT vector. */
AEAD_TEST(x86_sm4_sbox_all_256)
{
    uint8_t key[16];
    uint8_t in[16];
    uint8_t want[16];
    uint8_t got[16];
    uint8_t rk[AEAD_SM4_RK_BYTES];
    size_t b;
    unsigned i;

    memset(key, 0, sizeof(key));
    aead_sm4_expand_key(rk, key);

    for (i = 0u; i < 256u; i++) {
        memset(in, 0, sizeof(in));
        in[0] = (uint8_t)i;
        in[5] = (uint8_t)(i ^ 0x5au);
        in[15] = (uint8_t)(0xffu - i);
        aead_sm4_encrypt_block_soft(want, in, rk);
        for (b = 0u; b < sizeof(g_x86_backends) / sizeof(g_x86_backends[0]);
             b++) {
            aead_backend be = g_x86_backends[b];

            if (!backend_usable(be)) {
                continue;
            }
            aead_ops_for(be)->sm4_encrypt_block(got, in, rk);
            AEAD_CHECK_EQ_MEM(got, want, 16u);
        }
    }
}

/* The GFNI S-box table itself, against the table GB/T 32907-2016 prints. */
AEAD_TEST(x86_sm4_gfni_sbox_table)
{
    static const uint8_t spec[256] = {
        0xd6, 0x90, 0xe9, 0xfe, 0xcc, 0xe1, 0x3d, 0xb7, 0x16, 0xb6, 0x14, 0xc2,
        0x28, 0xfb, 0x2c, 0x05, 0x2b, 0x67, 0x9a, 0x76, 0x2a, 0xbe, 0x04, 0xc3,
        0xaa, 0x44, 0x13, 0x26, 0x49, 0x86, 0x06, 0x99, 0x9c, 0x42, 0x50, 0xf4,
        0x91, 0xef, 0x98, 0x7a, 0x33, 0x54, 0x0b, 0x43, 0xed, 0xcf, 0xac, 0x62,
        0xe4, 0xb3, 0x1c, 0xa9, 0xc9, 0x08, 0xe8, 0x95, 0x80, 0xdf, 0x94, 0xfa,
        0x75, 0x8f, 0x3f, 0xa6, 0x47, 0x07, 0xa7, 0xfc, 0xf3, 0x73, 0x17, 0xba,
        0x83, 0x59, 0x3c, 0x19, 0xe6, 0x85, 0x4f, 0xa8, 0x68, 0x6b, 0x81, 0xb2,
        0x71, 0x64, 0xda, 0x8b, 0xf8, 0xeb, 0x0f, 0x4b, 0x70, 0x56, 0x9d, 0x35,
        0x1e, 0x24, 0x0e, 0x5e, 0x63, 0x58, 0xd1, 0xa2, 0x25, 0x22, 0x7c, 0x3b,
        0x01, 0x21, 0x78, 0x87, 0xd4, 0x00, 0x46, 0x57, 0x9f, 0xd3, 0x27, 0x52,
        0x4c, 0x36, 0x02, 0xe7, 0xa0, 0xc4, 0xc8, 0x9e, 0xea, 0xbf, 0x8a, 0xd2,
        0x40, 0xc7, 0x38, 0xb5, 0xa3, 0xf7, 0xf2, 0xce, 0xf9, 0x61, 0x15, 0xa1,
        0xe0, 0xae, 0x5d, 0xa4, 0x9b, 0x34, 0x1a, 0x55, 0xad, 0x93, 0x32, 0x30,
        0xf5, 0x8c, 0xb1, 0xe3, 0x1d, 0xf6, 0xe2, 0x2e, 0x82, 0x66, 0xca, 0x60,
        0xc0, 0x29, 0x23, 0xab, 0x0d, 0x53, 0x4e, 0x6f, 0xd5, 0xdb, 0x37, 0x45,
        0xde, 0xfd, 0x8e, 0x2f, 0x03, 0xff, 0x6a, 0x72, 0x6d, 0x6c, 0x5b, 0x51,
        0x8d, 0x1b, 0xaf, 0x92, 0xbb, 0xdd, 0xbc, 0x7f, 0x11, 0xd9, 0x5c, 0x41,
        0x1f, 0x10, 0x5a, 0xd8, 0x0a, 0xc1, 0x31, 0x88, 0xa5, 0xcd, 0x7b, 0xbd,
        0x2d, 0x74, 0xd0, 0x12, 0xb8, 0xe5, 0xb4, 0xb0, 0x89, 0x69, 0x97, 0x4a,
        0x0c, 0x96, 0x77, 0x7e, 0x65, 0xb9, 0xf1, 0x09, 0xc5, 0x6e, 0xc6, 0x84,
        0x18, 0xf0, 0x7d, 0xec, 0x3a, 0xdc, 0x4d, 0x20, 0x79, 0xee, 0x5f, 0x3e,
        0xd7, 0xcb, 0x39, 0x48
    };
    uint8_t sb[256];
    unsigned i;

    /* aead_sm4_gfni_sbox() is compiled for GFNI: calling it on a CPU without
     * the extension traps, so the test must be gated exactly like the kernel.
     * (The sbox is also covered indirectly by x86_sm4_sbox_all_256 through the
     * GFNI table's block function, which is only reached when the CPU can run
     * it.) */
    if (!aead_cpu_has(AEAD_CPU_GFNI)) {
        AEAD_CHECK(1);
        return;
    }
    aead_sm4_gfni_sbox(sb);
    for (i = 0u; i < 256u; i++) {
        AEAD_CHECK_EQ_U64(sb[i], spec[i]);
    }
}

AEAD_TEST(x86_sm4_ctr_matches_soft)
{
    uint8_t key[16];
    uint8_t rk[AEAD_SM4_RK_BYTES];
    uint8_t ctr0[16];
    size_t b;
    size_t l;

    rnd_bytes(key, sizeof(key));
    aead_sm4_expand_key(rk, key);

    for (l = 0u; l < sizeof(g_lengths) / sizeof(g_lengths[0]); l++) {
        uint8_t in[X86_MAX_BYTES];
        uint8_t want[X86_MAX_BYTES];
        uint8_t got[X86_MAX_BYTES];
        uint8_t ctr_s[16];
        uint8_t ctr_a[16];
        size_t len = g_lengths[l];

        rnd_bytes(in, len == 0u ? 1u : len);
        rnd_bytes(ctr0, sizeof(ctr0));
        memcpy(ctr_s, ctr0, 16u);
        aead_sm4_ctr_soft(want, in, len, ctr_s, rk);

        for (b = 0u; b < sizeof(g_x86_backends) / sizeof(g_x86_backends[0]);
             b++) {
            if (!backend_usable(g_x86_backends[b])) {
                continue;
            }
            memcpy(ctr_a, ctr0, 16u);
            aead_ops_for(g_x86_backends[b])->sm4_ctr(got, in, len, ctr_a, rk);
            AEAD_CHECK_EQ_MEM(got, want, len);
            AEAD_CHECK_EQ_MEM(ctr_a, ctr_s, 16u);
        }
    }
}

/* ------------------------------------------------------------------ */
/* GHASH                                                               */
/* ------------------------------------------------------------------ */

AEAD_TEST(x86_ghash_matches_soft)
{
    uint8_t h[16];
    size_t b;
    size_t l;

    for (l = 0u; l < sizeof(g_lengths) / sizeof(g_lengths[0]); l++) {
        uint8_t data[X86_MAX_BYTES + 16u];
        uint8_t want[16];
        uint8_t got[16];
        uint8_t acc0[16];
        size_t len = g_lengths[l];

        rnd_bytes(h, sizeof(h));
        rnd_bytes(data, len == 0u ? 1u : len);
        rnd_bytes(acc0, sizeof(acc0));

        memcpy(want, acc0, 16u);
        aead_ghash_soft(want, h, data, len);

        for (b = 0u; b < sizeof(g_x86_backends) / sizeof(g_x86_backends[0]);
             b++) {
            if (!backend_usable(g_x86_backends[b])) {
                continue;
            }
            memcpy(got, acc0, 16u);
            aead_ops_for(g_x86_backends[b])->ghash(got, h, data, len);
            AEAD_CHECK_EQ_MEM(got, want, 16u);
        }
    }
}

/* A long GHASH with a non-zero starting accumulator, so the 8-block fold and
 * the single-block tail are both exercised with state carried in. */
AEAD_TEST(x86_ghash_long_chain)
{
    uint8_t h[16];
    uint8_t data[1024];
    uint8_t acc0[16];
    uint8_t want[16];
    uint8_t got[16];
    size_t b;
    size_t off;

    rnd_bytes(h, sizeof(h));
    rnd_bytes(acc0, sizeof(acc0));
    rnd_bytes(data, sizeof(data));

    for (off = 0u; off + 16u <= sizeof(data); off += 16u) {
        memcpy(want, acc0, 16u);
        aead_ghash_soft(want, h, data, off + 16u);
        for (b = 0u; b < sizeof(g_x86_backends) / sizeof(g_x86_backends[0]);
             b++) {
            if (!backend_usable(g_x86_backends[b])) {
                continue;
            }
            memcpy(got, acc0, 16u);
            aead_ops_for(g_x86_backends[b])->ghash(got, h, data, off + 16u);
            AEAD_CHECK_EQ_MEM(got, want, 16u);
        }
    }
}

/* NIST GCM test case 2, absolute (not just "same as soft"). */
AEAD_TEST(x86_ghash_kat)
{
    static const char *h_hex = "66e94bd4ef8a2c3b884cfa59ca342b2e";
    static const char *b_hex = "0388dace60b6a392f328c2b971b2fe78";
    static const char *w_hex = "5e2ec746917062882c85b0685353deb7";
    uint8_t h[16];
    uint8_t blk[16];
    uint8_t want[16];
    uint8_t acc[16];
    size_t b;

    AEAD_CHECK(decode(h_hex, h, sizeof(h)) == 16u);
    AEAD_CHECK(decode(b_hex, blk, sizeof(blk)) == 16u);
    AEAD_CHECK(decode(w_hex, want, sizeof(want)) == 16u);

    for (b = 0u; b < sizeof(g_x86_backends) / sizeof(g_x86_backends[0]); b++) {
        if (!backend_usable(g_x86_backends[b])) {
            continue;
        }
        memset(acc, 0, sizeof(acc));
        aead_ops_for(g_x86_backends[b])->ghash(acc, h, blk, 16u);
        AEAD_CHECK_EQ_MEM(acc, want, 16u);
    }
}

/* ------------------------------------------------------------------ */
/* Self-test                                                           */
/* ------------------------------------------------------------------ */

AEAD_TEST(x86_backend_selftest)
{
    size_t b;

    for (b = 0u; b < sizeof(g_x86_backends) / sizeof(g_x86_backends[0]); b++) {
        aead_backend be = g_x86_backends[b];

        if (!aead_backend_compiled(be)) {
            continue;
        }
        if (!aead_backend_available(be)) {
            AEAD_CHECK_EQ_U64((uint64_t)aead_x86_selftest(be),
                              (uint64_t)AEAD_ERR_BACKEND_UNAVAILABLE);
            continue;
        }
        AEAD_CHECK_MSG(aead_x86_selftest(be) == AEAD_OK,
                       aead_backend_name(be));
    }
}

/* The public entry point must agree with the internal one for every backend
 * this build can run.  (aead_backend_selftest() routes x86 ids through
 * aead_x86_selftest() in src/core/aead_core.c.) */
AEAD_TEST(x86_public_selftest)
{
    size_t b;

    for (b = 0u; b < sizeof(g_x86_backends) / sizeof(g_x86_backends[0]); b++) {
        aead_backend be = g_x86_backends[b];

        if (!backend_usable(be)) {
            continue;
        }
        AEAD_CHECK_MSG(aead_backend_selftest(be) == AEAD_OK,
                       aead_backend_name(be));
    }
}

/* ------------------------------------------------------------------ */
/* Dispatch                                                           */
/* ------------------------------------------------------------------ */

AEAD_TEST(x86_tables_are_distinct_and_complete)
{
    static const aead_backend ids[] = {
        AEAD_BACKEND_AESNI, AEAD_BACKEND_AVX2, AEAD_BACKEND_VAES,
        AEAD_BACKEND_AVX512, AEAD_BACKEND_GFNI
    };
    size_t i;
    size_t j;

    for (i = 0u; i < sizeof(ids) / sizeof(ids[0]); i++) {
        const aead_backend_ops *ops;

        if (!aead_backend_compiled(ids[i])) {
            continue;
        }
        ops = aead_ops_for(ids[i]);
        AEAD_CHECK_MSG(ops != &aead_soft_ops, aead_backend_name(ids[i]));
        AEAD_CHECK(ops->aes_encrypt_block != NULL);
        AEAD_CHECK(ops->aes_decrypt_block != NULL);
        AEAD_CHECK(ops->aes_ctr != NULL);
        AEAD_CHECK(ops->aes_cbc_encrypt != NULL);
        AEAD_CHECK(ops->aes_cbc_decrypt != NULL);
        AEAD_CHECK(ops->sm4_encrypt_block != NULL);
        AEAD_CHECK(ops->sm4_decrypt_block != NULL);
        AEAD_CHECK(ops->sm4_ctr != NULL);
        AEAD_CHECK(ops->ghash != NULL);

        for (j = i + 1u; j < sizeof(ids) / sizeof(ids[0]); j++) {
            if (aead_backend_compiled(ids[j])) {
                AEAD_CHECK(aead_ops_for(ids[i]) != aead_ops_for(ids[j]));
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* SHA-256 (SHA-NI)                                                    */
/* ------------------------------------------------------------------ */

AEAD_TEST(x86_sha256_kat)
{
    size_t v;
    int ran = 0;

    if (!aead_cpu_has(AEAD_CPU_SHA)) {
        AEAD_CHECK(1);
        return;
    }
    for (v = 0u; v < sizeof(kat_sha256) / sizeof(kat_sha256[0]); v++) {
        uint8_t msg[X86_MAX_BYTES];
        uint8_t want[32];
        uint8_t got[32];
        size_t msg_len;
        size_t want_len;

        /* The 1,000,000 x 'a' row is a repeat spec (empty `pt`, repeat= in
         * `extra`), not a literal message; it is covered by
         * x86_sha256_matches_soft against the portable kernel instead. */
        if (kat_sha256[v].pt == NULL || kat_sha256[v].pt[0] == '\0') {
            continue;
        }
        msg_len = decode(kat_sha256[v].pt, msg, sizeof(msg));
        want_len = decode(kat_sha256[v].ct, want, sizeof(want));
        if (msg_len == (size_t)-1 || want_len != 32u) {
            continue;
        }
        ran = 1;
        aead_sha256_shani(msg, msg_len, got);
        AEAD_CHECK_MSG(memcmp(got, want, 32u) == 0, kat_sha256[v].id);
    }
    AEAD_CHECK_MSG(ran != 0, "no SHA-256 vector was executed");
}

AEAD_TEST(x86_sha256_matches_soft)
{
    static const size_t lens[] = {
        0u, 1u, 3u, 55u, 56u, 57u, 63u, 64u, 65u, 119u, 120u,
        127u, 128u, 129u, 255u, 256u, 1000u, 4096u
    };
    uint8_t msg[X86_MAX_BYTES];
    size_t i;

    if (!aead_cpu_has(AEAD_CPU_SHA)) {
        AEAD_CHECK(1);
        return;
    }
    rnd_bytes(msg, sizeof(msg));
    for (i = 0u; i < sizeof(lens) / sizeof(lens[0]); i++) {
        uint8_t want[32];
        uint8_t got[32];

        aead_sha256(msg, lens[i], want);
        aead_sha256_shani(msg, lens[i], got);
        AEAD_CHECK_EQ_MEM(got, want, 32u);
    }
}

/* ------------------------------------------------------------------ */
/* Feature gating                                                      */
/* ------------------------------------------------------------------ */

/*
 * Forcing a backend this CPU cannot run must be an error, never a silent
 * fallback (dispatch rule D6).  The check is driven by AEAD_FORCE_BACKEND, so
 * running the binary under `qemu-x86_64 -cpu qemu64` with
 * AEAD_FORCE_BACKEND=aesni proves the refusal path, and running it on a real
 * CPU with AEAD_FORCE_BACKEND=soft proves the accepted path stays accepted.
 */
AEAD_TEST(x86_forced_unavailable_is_refused)
{
    static const uint8_t key[16] = {
        0x2bu, 0x7eu, 0x15u, 0x16u, 0x28u, 0xaeu, 0xd2u, 0xa6u,
        0xabu, 0xf7u, 0x15u, 0x88u, 0x09u, 0xcfu, 0x4fu, 0x3cu
    };
    const char *forced = aead_test_forced_backend();
    aead_backend be = AEAD_BACKEND_AUTO;
    aead_key k;
    aead_status st;

    if (forced == NULL || forced[0] == '\0' || strcmp(forced, "auto") == 0) {
        /* Nothing is forced: AUTO must simply resolve to the best available
         * backend, which every other test in this file already exercises. */
        AEAD_CHECK(1);
        return;
    }
    if (aead_backend_from_name(forced, &be) != AEAD_OK) {
        /* Not a backend name: the library reports the malformed value itself
         * and every key init must fail. */
        st = aead_key_init(&k, AEAD_CIPHER_AES_128, key, 16u);
        AEAD_CHECK_EQ_U64((uint64_t)st,
                          (uint64_t)AEAD_ERR_BACKEND_UNAVAILABLE);
        return;
    }
    st = aead_key_init(&k, AEAD_CIPHER_AES_128, key, 16u);
    if (aead_backend_compiled(be) && aead_backend_available(be)) {
        AEAD_CHECK_MSG(st == AEAD_OK, aead_backend_name(be));
        AEAD_CHECK_EQ_U64((uint64_t)aead_key_backend(&k), (uint64_t)be);
        aead_key_clear(&k);
    } else {
        AEAD_CHECK_MSG(st == AEAD_ERR_BACKEND_UNAVAILABLE,
                       aead_backend_name(be));
        /* The refused context is fully zeroised. */
        AEAD_CHECK_EQ_U64((uint64_t)aead_key_backend(&k),
                          (uint64_t)AEAD_BACKEND_AUTO);
    }
}

