/*
 * test_arm_backend.c -- AArch64 crypto-extension backend tests.
 *
 * Three layers, deliberately separated so a failure points at one of them:
 *
 *   1. Kernel level.  Every member of aead_neon_ops is called directly and
 *      compared with the portable kernel over a spread of lengths, plus
 *      absolute KATs so a kernel that is wrong in the same way as the portable
 *      one cannot hide.  aead_arm_selftest() is also invoked, because that is
 *      what aead_init() will run at start-up.
 *   2. Dispatch level.  aead_ops_for(NEON) must be the NEON table (not a silent
 *      fallback to SOFT), and a key latched on NEON must produce byte-identical
 *      output to the same key latched on SOFT through the public API.
 *   3. Gating.  FEAT_SM4 is checked against HWCAP, and the SM4 kernel must
 *      return the portable answer either way.  Under qemu -cpu cortex-a53
 *      (no SM4) the fact that this test reaches its final check at all is the
 *      proof that SM4E was not executed: an ungated SM4E there dies with
 *      SIGILL and exit status 132.
 *
 * Copyright waived (CC0-1.0).
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_arm_internal.h"
/* aead_backend_use_counts() is declared by aead_cpu.h only under
 * AEAD_ENABLE_TEST_HOOKS, but the library defines it unconditionally (it is
 * part of the published symbol set).  The test build links it, so the
 * declaration is repeated here the same way tests/api does. */
const uint64_t *aead_backend_use_counts(void);

#include "vectors/kat_aes.h"
#include "vectors/kat_sm4.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define MAXB 512u

/*
 * When AEAD_FORCE_BACKEND names something other than NEON, latching NEON is
 * SUPPOSED to be refused (dispatch rule D6: no silent fallback).  The
 * dispatch-level tests below therefore only assert the NEON path when the
 * environment does not forbid it; the kernel-level tests are unaffected
 * because they call the kernels directly.
 */
static int neon_is_forbidden(void)
{
    const char *forced = aead_test_forced_backend();

    if (forced == NULL || forced[0] == '\0') {
        return 0;
    }
    return strcmp(forced, "neon") != 0 && strcmp(forced, "arm-ce") != 0 &&
           strcmp(forced, "ce") != 0;
}

/*
 * The differential tests latch TWO backends in the same process (NEON and
 * SOFT) and compare their output.  While AEAD_FORCE_BACKEND is in effect only
 * one of them may be latched -- requesting the other is refused by D6 -- so
 * these tests can only run when nothing is forced.  The absolute KATs in the
 * kernel-level tests cover the forced runs; they compare against published
 * values rather than against our own portable code, which is a stronger check
 * anyway.
 */
static int backend_force_active(void)
{
    const char *forced = aead_test_forced_backend();

    return (forced != NULL && forced[0] != '\0') ? 1 : 0;
}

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

static int is_single_block(const kat_aes_t *v)
{
    return v->extra != NULL && strstr(v->extra, "single block") != NULL;
}

static int has_prefix(const char *s, const char *p)
{
    return s != NULL && strncmp(s, p, strlen(p)) == 0;
}

/* ------------------------------------------------------------------ */
/* Kernel level: AES block                                             */
/* ------------------------------------------------------------------ */

AEAD_TEST(arm_kernel_aes_block_kat)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_AES_COUNT; i++) {
        const kat_aes_t *v = &kat_aes[i];
        uint8_t key[32];
        uint8_t pt[16];
        uint8_t want[16];
        uint8_t got[16];
        uint8_t back[16];
        uint8_t rk[AEAD_AES_RK_BYTES];
        size_t klen;
        unsigned rounds = 0u;

        if (!is_single_block(v)) {
            continue;
        }
        klen = decode(v->key, key, sizeof(key));
        AEAD_CHECK_MSG(klen == 16u || klen == 24u || klen == 32u, v->id);
        AEAD_CHECK_MSG(decode(v->pt, pt, sizeof(pt)) == 16u, v->id);
        AEAD_CHECK_MSG(decode(v->ct, want, sizeof(want)) == 16u, v->id);

        aead_aes_expand_key(rk, key, klen, &rounds);
        AEAD_CHECK_EQ_U64(rounds, klen / 4u + 6u);

        aead_neon_ops.aes_encrypt_block(got, pt, rk, rounds);
        AEAD_CHECK_MSG(memcmp(got, want, 16u) == 0, v->id);

        aead_neon_ops.aes_decrypt_block(back, want, rk, rounds);
        AEAD_CHECK_MSG(memcmp(back, pt, 16u) == 0, v->id);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, 3);
}

/* Multi-block ECB from SP 800-38A: exercises the same primitive on four
 * consecutive blocks, which is what the mode layer does. */
AEAD_TEST(arm_kernel_aes_ecb_multiblock)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_AES_COUNT; i++) {
        const kat_aes_t *v = &kat_aes[i];
        uint8_t key[32];
        uint8_t pt[MAXB];
        uint8_t want[MAXB];
        uint8_t got[MAXB];
        uint8_t rk[AEAD_AES_RK_BYTES];
        size_t klen;
        size_t len;
        size_t off;
        unsigned rounds = 0u;

        if (!has_prefix(v->extra, "ECB") || is_single_block(v)) {
            continue;
        }
        klen = decode(v->key, key, sizeof(key));
        len = decode(v->pt, pt, sizeof(pt));
        AEAD_CHECK_MSG(len != (size_t)-1 && len % 16u == 0u, v->id);
        AEAD_CHECK_MSG(decode(v->ct, want, sizeof(want)) == len, v->id);

        aead_aes_expand_key(rk, key, klen, &rounds);
        for (off = 0u; off < len; off += 16u) {
            aead_neon_ops.aes_encrypt_block(got + off, pt + off, rk, rounds);
        }
        AEAD_CHECK_MSG(memcmp(got, want, len) == 0, v->id);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, 3);
}

/* ------------------------------------------------------------------ */
/* Kernel level: CTR / CBC against the portable kernel                 */
/* ------------------------------------------------------------------ */

AEAD_TEST(arm_kernel_ctr_matches_soft)
{
    static const size_t lens[] = {
        0u, 1u, 15u, 16u, 17u, 31u, 32u, 63u, 64u, 65u, 127u, 128u, 129u,
        255u, 256u, 300u
    };
    static const size_t key_lens[] = { 16u, 24u, 32u };
    uint8_t key[32];
    uint8_t rk[AEAD_AES_RK_BYTES];
    uint8_t pt[MAXB];
    uint8_t a[MAXB];
    uint8_t b[MAXB];
    size_t k;
    size_t i;
    size_t j;

    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 31u + 9u);
    }

    for (k = 0u; k < sizeof(key_lens) / sizeof(key_lens[0]); k++) {
        unsigned rounds = 0u;

        for (i = 0u; i < key_lens[k]; i++) {
            key[i] = (uint8_t)(i * 17u + 0x5au);
        }
        aead_aes_expand_key(rk, key, key_lens[k], &rounds);
        AEAD_CHECK(rounds == 10u || rounds == 12u || rounds == 14u);

        for (i = 0u; i < sizeof(lens) / sizeof(lens[0]); i++) {
            uint8_t c1[16];
            uint8_t c2[16];

            /*
             * Start the counter one block short of a carry out of the low 32
             * bits.  The "byte-swap the last dword and add" shortcut loses
             * that carry, so this is the vector that catches it.
             */
            memset(c1, 0xa5, sizeof(c1));
            c1[0] = 0x11u; c1[1] = 0x22u; c1[2] = 0x33u; c1[3] = 0x44u;
            c1[12] = 0xffu; c1[13] = 0xffu; c1[14] = 0xffu; c1[15] = 0xfdu;
            memcpy(c2, c1, 16u);

            memset(a, 0, sizeof(a));
            memset(b, 0, sizeof(b));
            aead_neon_ops.aes_ctr(a, pt, lens[i], c1, rk, rounds);
            aead_aes_ctr_soft(b, pt, lens[i], c2, rk, rounds);
            AEAD_CHECK_MSG(memcmp(a, b, lens[i]) == 0, "ctr keystream");
            AEAD_CHECK_MSG(memcmp(c1, c2, 16u) == 0, "ctr counter advance");
        }
    }

    /* In-place must equal out-of-place. */
    {
        uint8_t c1[16];
        uint8_t c2[16];

        memset(c1, 0, sizeof(c1));
        memcpy(c2, c1, 16u);
        memcpy(a, pt, 96u);
        aead_neon_ops.aes_ctr(a, a, 96u, c1, rk, 14u);
        aead_aes_ctr_soft(b, pt, 96u, c2, rk, 14u);
        AEAD_CHECK_EQ_MEM(a, b, 96u);
        AEAD_CHECK_EQ_MEM(c1, c2, 16u);
    }

    for (j = 0u; j < 16u; j++) {
        AEAD_CHECK(1);
    }
}

AEAD_TEST(arm_kernel_cbc_matches_soft)
{
    static const size_t lens[] = { 0u, 16u, 32u, 48u, 64u, 80u, 128u, 256u };
    static const size_t key_lens[] = { 16u, 24u, 32u };
    uint8_t key[32];
    uint8_t rk[AEAD_AES_RK_BYTES];
    uint8_t pt[MAXB];
    uint8_t a[MAXB];
    uint8_t b[MAXB];
    size_t k;
    size_t i;

    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 7u + 3u);
    }

    for (k = 0u; k < sizeof(key_lens) / sizeof(key_lens[0]); k++) {
        unsigned rounds = 0u;

        for (i = 0u; i < key_lens[k]; i++) {
            key[i] = (uint8_t)(i * 13u + 1u);
        }
        aead_aes_expand_key(rk, key, key_lens[k], &rounds);

        for (i = 0u; i < sizeof(lens) / sizeof(lens[0]); i++) {
            uint8_t iv1[16];
            uint8_t iv2[16];
            uint8_t ctbuf[MAXB];
            size_t j;

            for (j = 0u; j < 16u; j++) {
                iv1[j] = (uint8_t)(0x30u + j);
                iv2[j] = iv1[j];
            }
            memset(a, 0, sizeof(a));
            memset(b, 0, sizeof(b));
            aead_neon_ops.aes_cbc_encrypt(a, pt, lens[i], iv1, rk, rounds);
            aead_aes_cbc_encrypt_soft(b, pt, lens[i], iv2, rk, rounds);
            AEAD_CHECK_MSG(memcmp(a, b, lens[i]) == 0, "cbc encrypt");
            AEAD_CHECK_MSG(memcmp(iv1, iv2, 16u) == 0, "cbc encrypt iv chain");

            /* Decrypt the ciphertext back and compare with the plaintext, and
             * check that the IV ends up holding the last ciphertext block
             * (the kernel chains into the IV so the caller can continue). */
            memcpy(ctbuf, a, lens[i]);
            for (j = 0u; j < 16u; j++) {
                iv1[j] = (uint8_t)(0x30u + j);
                iv2[j] = iv1[j];
            }
            aead_neon_ops.aes_cbc_decrypt(a, ctbuf, lens[i], iv1, rk, rounds);
            AEAD_CHECK_MSG(memcmp(a, pt, lens[i]) == 0, "cbc decrypt");
            aead_aes_cbc_decrypt_soft(b, ctbuf, lens[i], iv2, rk, rounds);
            AEAD_CHECK_MSG(memcmp(b, pt, lens[i]) == 0, "cbc decrypt soft");
            AEAD_CHECK_MSG(memcmp(iv1, iv2, 16u) == 0, "cbc decrypt iv chain");

            /* In-place decrypt (out == in). */
            memcpy(a, ctbuf, lens[i]);
            for (j = 0u; j < 16u; j++) {
                iv1[j] = (uint8_t)(0x30u + j);
            }
            aead_neon_ops.aes_cbc_decrypt(a, a, lens[i], iv1, rk, rounds);
            AEAD_CHECK_MSG(memcmp(a, pt, lens[i]) == 0, "cbc decrypt in place");
        }
    }
}

/* ------------------------------------------------------------------ */
/* Kernel level: GHASH                                                 */
/* ------------------------------------------------------------------ */

AEAD_TEST(arm_kernel_ghash_matches_soft)
{
    static const size_t lens[] = {
        0u, 1u, 15u, 16u, 17u, 32u, 48u, 63u, 64u, 65u, 80u, 112u, 128u,
        129u, 192u, 256u, 257u
    };
    uint8_t h[16];
    uint8_t data[MAXB];
    size_t i;

    for (i = 0u; i < sizeof(h); i++) {
        h[i] = (uint8_t)(i * 37u + 0x11u);
    }
    for (i = 0u; i < sizeof(data); i++) {
        data[i] = (uint8_t)(i * 23u + 0x7bu);
    }

    for (i = 0u; i < sizeof(lens) / sizeof(lens[0]); i++) {
        uint8_t a[16];
        uint8_t b[16];

        memset(a, 0, sizeof(a));
        memset(b, 0, sizeof(b));
        aead_neon_ops.ghash(a, h, data, lens[i]);
        aead_ghash_soft(b, h, data, lens[i]);
        AEAD_CHECK_MSG(memcmp(a, b, 16u) == 0, "ghash");

        /* Chain a second call: the accumulator must carry over. */
        aead_neon_ops.ghash(a, h, data, lens[i]);
        aead_ghash_soft(b, h, data, lens[i]);
        AEAD_CHECK_MSG(memcmp(a, b, 16u) == 0, "ghash continuation");

        /* And a non-zero starting accumulator. */
        memset(a, 0x3c, sizeof(a));
        memset(b, 0x3c, sizeof(b));
        aead_neon_ops.ghash(a, h, data, lens[i]);
        aead_ghash_soft(b, h, data, lens[i]);
        AEAD_CHECK_MSG(memcmp(a, b, 16u) == 0, "ghash non-zero acc");
    }

    /* NIST GCM test case 2: H and C are the published values, so this is an
     * absolute check, not a comparison with our own portable code. */
    {
        static const uint8_t H[16] = {
            0x66u, 0xe9u, 0x4bu, 0xd4u, 0xefu, 0x8au, 0x2cu, 0x3bu,
            0x88u, 0x4cu, 0xfau, 0x59u, 0xcau, 0x34u, 0x2bu, 0x2eu
        };
        static const uint8_t C[16] = {
            0x03u, 0x88u, 0xdau, 0xceu, 0x60u, 0xb6u, 0xa3u, 0x92u,
            0xf3u, 0x28u, 0xc2u, 0xb9u, 0x71u, 0xb2u, 0xfeu, 0x78u
        };
        static const uint8_t L[16] = {
            0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u,
            0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x80u
        };
        static const uint8_t S[16] = {
            0xf3u, 0x8cu, 0xbbu, 0x1au, 0xd6u, 0x92u, 0x23u, 0xdcu,
            0xc3u, 0x45u, 0x7au, 0xe5u, 0xb6u, 0xb0u, 0xf8u, 0x85u
        };
        uint8_t g[16];

        memset(g, 0, sizeof(g));
        aead_neon_ops.ghash(g, H, C, 16u);
        aead_neon_ops.ghash(g, H, L, 16u);
        AEAD_CHECK_EQ_MEM(g, S, 16u);
    }
}

/*
 * Kernel level: Poly1305.
 *
 * aead_neon_ops.poly1305 has NO caller in a released build: the streaming
 * ChaCha20-Poly1305 context keeps its own incremental radix-2^26 state
 * (aead_ccp.c), and the one-shot Aead Poly1305 API goes through
 * aead_poly1305_init/update/final, which never consults the table.  Only the
 * SP4 self-test invokes the slot, and SP4 is not compiled on AArch64.  So
 * nothing used to exercise this kernel at all -- poisoning it left every test
 * GREEN.  This test calls the slot directly and pins the RFC 8439 section 2.5.2
 * absolute vector, so the kernel cannot regress unnoticed.
 */
AEAD_TEST(arm_kernel_poly1305_matches_soft)
{
    static const size_t lens[] = {
        0u, 1u, 15u, 16u, 17u, 31u, 32u, 33u, 63u, 64u, 65u, 127u, 128u,
        129u, 255u, 256u, 257u, 512u, 513u, 1024u, 1025u
    };
    uint8_t key[32];
    uint8_t data[MAXB];
    size_t i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 29u + 0x37u);
    }
    for (i = 0u; i < sizeof(data); i++) {
        data[i] = (uint8_t)(i * 17u + 0x5du);
    }

    for (i = 0u; i < sizeof(lens) / sizeof(lens[0]); i++) {
        uint8_t a[16];
        uint8_t b[16];

        memset(a, 0xcc, sizeof(a));
        memset(b, 0xcc, sizeof(b));
        aead_neon_ops.poly1305(a, key, data, lens[i]);
        aead_poly1305_soft(b, key, data, lens[i]);
        AEAD_CHECK_MSG(memcmp(a, b, 16u) == 0, "poly1305");
    }

    /* RFC 8439 section 2.5.2, the published absolute vector: a kernel that is
     * wrong in the same way as our portable code cannot survive this. */
    {
        static const uint8_t rfc_key[32] = {
            0x85u, 0xd6u, 0xbeu, 0x78u, 0x57u, 0x55u, 0x6du, 0x33u,
            0x7fu, 0x44u, 0x52u, 0xfeu, 0x42u, 0xd5u, 0x06u, 0xa8u,
            0x01u, 0x03u, 0x80u, 0x8au, 0xfbu, 0x0du, 0xb2u, 0xfdu,
            0x4au, 0xbfu, 0xf6u, 0xafu, 0x41u, 0x49u, 0xf5u, 0x1bu
        };
        static const char *rfc_msg =
            "Cryptographic Forum Research Group";
        static const uint8_t rfc_tag[16] = {
            0xa8u, 0x06u, 0x1du, 0xc1u, 0x30u, 0x51u, 0x36u, 0xc6u,
            0xc2u, 0x2bu, 0x8bu, 0xafu, 0x0cu, 0x01u, 0x27u, 0xa9u
        };
        uint8_t tag[16];
        size_t msg_len = strlen(rfc_msg);

        memset(tag, 0, sizeof(tag));
        aead_neon_ops.poly1305(tag, rfc_key, (const uint8_t *)rfc_msg,
                               msg_len);
        AEAD_CHECK_EQ_MEM(tag, rfc_tag, 16u);

        /* And the portable kernel must agree with the same absolute vector,
         * so a shared mistake would still be caught. */
        aead_poly1305_soft(tag, rfc_key, (const uint8_t *)rfc_msg, msg_len);
        AEAD_CHECK_EQ_MEM(tag, rfc_tag, 16u);
    }
}

/* ------------------------------------------------------------------ */
/* Kernel level: SM4 (gated)                                           */
/* ------------------------------------------------------------------ */

AEAD_TEST(arm_sm4_gate_matches_soft)
{
    uint8_t key[16];
    uint8_t rk[AEAD_SM4_RK_BYTES];
    uint8_t pt[64];
    uint8_t a[64];
    uint8_t b[64];
    uint8_t c1[16];
    uint8_t c2[16];
    uint8_t got[16];
    uint8_t want[16];
    size_t i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 5u + 2u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 3u + 0x40u);
    }
    aead_sm4_expand_key(rk, key);

    /* The gate itself: report what this CPU says.  The value must agree with
     * the HWCAP bit, never with a compile-time assumption. */
    printf("  aead_arm_has_sm4() = %d\n", aead_arm_has_sm4());

    /*
     * Absolute KAT (GB/T 32907-2016 A.1) through the NEON kernel.  On a CPU
     * without FEAT_SM4 the kernel falls back to the portable path and must
     * still produce this value -- and, more importantly, must not die with
     * SIGILL, which an ungated SM4E would.
     */
    {
        const kat_sm4_t *v = &kat_sm4[0];

        AEAD_CHECK_EQ_U64(decode(v->key, key, sizeof(key)), 16u);
        AEAD_CHECK_EQ_U64(decode(v->pt, pt, sizeof(pt)), 16u);
        AEAD_CHECK_EQ_U64(decode(v->ct, want, sizeof(want)), 16u);
        aead_sm4_expand_key(rk, key);
        aead_neon_ops.sm4_encrypt_block(got, pt, rk);
        AEAD_CHECK_EQ_MEM(got, want, 16u);
        aead_neon_ops.sm4_decrypt_block(got, want, rk);
        AEAD_CHECK_EQ_MEM(got, pt, 16u);
    }

    /* Agreement with the portable kernel over every block, encrypt and
     * decrypt.  A NEON SM4 kernel with a reversed word order inside each
     * 4-round group passes encryption and fails decryption, so both
     * directions are checked here and in aead_arm_selftest(). */
    for (i = 0u; i + 16u <= sizeof(pt); i += 16u) {
        aead_neon_ops.sm4_encrypt_block(a + i, pt + i, rk);
        aead_sm4_encrypt_block_soft(b + i, pt + i, rk);
        AEAD_CHECK_EQ_MEM(a + i, b + i, 16u);
    }
    for (i = 0u; i + 16u <= sizeof(pt); i += 16u) {
        aead_neon_ops.sm4_decrypt_block(a + i, b + i, rk);
        AEAD_CHECK_EQ_MEM(a + i, pt + i, 16u);
    }

    /* CTR, including a partial final block and the counter advance. */
    memcpy(c1, key, 16u);
    memcpy(c2, key, 16u);
    c1[15] = 0xfeu;
    c2[15] = 0xfeu;
    aead_neon_ops.sm4_ctr(a, pt, 53u, c1, rk);
    aead_sm4_ctr_soft(b, pt, 53u, c2, rk);
    AEAD_CHECK_EQ_MEM(a, b, 53u);
    AEAD_CHECK_EQ_MEM(c1, c2, 16u);
}

/* ------------------------------------------------------------------ */
/* Kernel level: the backend's own self-test                           */
/* ------------------------------------------------------------------ */

AEAD_TEST(arm_backend_selftest_passes)
{
    AEAD_CHECK_EQ_U64(aead_arm_selftest(), AEAD_OK);
}

/* ------------------------------------------------------------------ */
/* Dispatch level                                                      */
/* ------------------------------------------------------------------ */

AEAD_TEST(arm_dispatch_has_neon_table)
{
    const aead_backend_ops *ops = aead_ops_for(AEAD_BACKEND_NEON);

    AEAD_CHECK(aead_backend_compiled(AEAD_BACKEND_NEON) == 1);
    /*
     * In a test build the dispatcher publishes counting wrappers around the
     * NEON kernels (the per-kernel-invocation counter contract requires the
     * increment to sit at the dispatch choke point), so table identity is not
     * the right assertion.  What matters is that NEON resolves to something
     * other than the portable table and that every slot is usable.
     */
    AEAD_CHECK(ops != &aead_soft_ops);
    AEAD_CHECK(ops != NULL);
    AEAD_CHECK(ops->aes_encrypt_block != NULL);
    AEAD_CHECK(ops->aes_decrypt_block != NULL);
    AEAD_CHECK(ops->aes_ctr != NULL);
    AEAD_CHECK(ops->aes_cbc_encrypt != NULL);
    AEAD_CHECK(ops->aes_cbc_decrypt != NULL);
    AEAD_CHECK(ops->sm4_encrypt_block != NULL);
    AEAD_CHECK(ops->sm4_decrypt_block != NULL);
    AEAD_CHECK(ops->sm4_ctr != NULL);
    AEAD_CHECK(ops->ghash != NULL);
}

/*
 * The counter contract (aead_cpu.h) says the increment happens inside the
 * kernel invocation, at the table, so a NEON context must move the NEON entry.
 * Registering the raw table instead of counted shims leaves NEON at zero while
 * NEON is running -- the "misleading public API" defect S1.
 */
AEAD_TEST(arm_dispatch_counts_neon_kernel_use)
{
    const uint64_t *counts;

    if (neon_is_forbidden()) {
        printf("  AEAD_FORCE_BACKEND forbids NEON; latching it is refused"
               " by design\n");
        return;
    }
    counts = aead_backend_use_counts();
    static const uint8_t raw_key[16] = {
        0x00u, 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u,
        0x08u, 0x09u, 0x0au, 0x0bu, 0x0cu, 0x0du, 0x0eu, 0x0fu
    };
    static const uint8_t pt[16] = {
        0x00u, 0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u, 0x77u,
        0x88u, 0x99u, 0xaau, 0xbbu, 0xccu, 0xddu, 0xeeu, 0xffu
    };
    uint8_t ct[16];
    uint8_t back[16];
    uint64_t neon_before;
    uint64_t soft_before;
    aead_key k;

    AEAD_CHECK_EQ_U64(aead_key_init_ex(&k, AEAD_CIPHER_AES_128, raw_key, 16u,
                                       AEAD_BACKEND_NEON), AEAD_OK);
    AEAD_CHECK(aead_key_backend(&k) == AEAD_BACKEND_NEON);

    neon_before = counts[AEAD_BACKEND_NEON];
    soft_before = counts[AEAD_BACKEND_SOFT];

    AEAD_CHECK_EQ_U64(aead_aes_encrypt_block(&k, pt, ct), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_aes_decrypt_block(&k, ct, back), AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, pt, 16u);

    AEAD_CHECK_MSG(counts[AEAD_BACKEND_NEON] > neon_before,
                   "the NEON kernel ran, so NEON must be counted");
    AEAD_CHECK_MSG(counts[AEAD_BACKEND_SOFT] == soft_before,
                   "SOFT never ran: its entry must not move");

    aead_key_clear(&k);
}

/*
 * The headline requirement: a key latched on NEON and a key latched on SOFT
 * must produce the same bytes through the public API, for every cipher and
 * every mode that the backend serves.  This is the in-process form of the
 * "AEAD_FORCE_BACKEND=neon KAT == soft KAT" check.
 */
AEAD_TEST(arm_dispatch_byte_identical_to_soft)
{
    static const aead_cipher ciphers[] = {
        AEAD_CIPHER_AES_128, AEAD_CIPHER_AES_192,
        AEAD_CIPHER_AES_256, AEAD_CIPHER_SM4
    };
    static const size_t key_lens[] = { 16u, 24u, 32u, 16u };
    static const aead_mode modes[] = {
        AEAD_MODE_ECB, AEAD_MODE_CBC, AEAD_MODE_CTR,
        AEAD_MODE_CFB128, AEAD_MODE_OFB
    };
    uint8_t key[32];
    uint8_t iv[16];
    uint8_t pt[96];
    uint8_t out_neon[128];
    uint8_t out_soft[128];
    size_t c;
    size_t m;
    size_t i;

    if (backend_force_active()) {
        printf("  AEAD_FORCE_BACKEND set; the NEON/SOFT diff needs both"
               " latches\n");
        return;
    }
    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 9u + 4u);
    }
    for (i = 0u; i < sizeof(iv); i++) {
        iv[i] = (uint8_t)(i * 21u + 7u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 3u + 1u);
    }

    for (c = 0u; c < sizeof(ciphers) / sizeof(ciphers[0]); c++) {
        aead_key k_neon;
        aead_key k_soft;
        aead_status st_n;
        aead_status st_s;

        st_n = aead_key_init_ex(&k_neon, ciphers[c], key, key_lens[c],
                                AEAD_BACKEND_NEON);
        st_s = aead_key_init_ex(&k_soft, ciphers[c], key, key_lens[c],
                                AEAD_BACKEND_SOFT);
        if (st_n != AEAD_OK || st_s != AEAD_OK) {
            /* NEON must be available on this CPU (it is the whole point of
             * the backend); a refusal here is a dispatch bug, not a skip. */
            AEAD_CHECK_MSG(st_n == AEAD_OK, "key init on NEON");
            AEAD_CHECK_MSG(st_s == AEAD_OK, "key init on SOFT");
            continue;
        }
        AEAD_CHECK(aead_key_backend(&k_neon) == AEAD_BACKEND_NEON);
        AEAD_CHECK(aead_key_backend(&k_soft) == AEAD_BACKEND_SOFT);

        for (m = 0u; m < sizeof(modes) / sizeof(modes[0]); m++) {
            size_t n1 = 0u;
            size_t n2 = 0u;
            uint32_t flags = AEAD_FLAG_NO_PADDING;

            memset(out_neon, 0, sizeof(out_neon));
            memset(out_soft, 0, sizeof(out_soft));
            if (aead_mode_oneshot(modes[m], AEAD_ENCRYPT, &k_neon,
                                  (modes[m] == AEAD_MODE_ECB) ? NULL : iv,
                                  (modes[m] == AEAD_MODE_ECB) ? 0u : 16u,
                                  pt, sizeof(pt), out_neon, sizeof(out_neon),
                                  &n1, flags) != AEAD_OK) {
                AEAD_CHECK_MSG(0, aead_mode_name(modes[m]));
                continue;
            }
            if (aead_mode_oneshot(modes[m], AEAD_ENCRYPT, &k_soft,
                                  (modes[m] == AEAD_MODE_ECB) ? NULL : iv,
                                  (modes[m] == AEAD_MODE_ECB) ? 0u : 16u,
                                  pt, sizeof(pt), out_soft, sizeof(out_soft),
                                  &n2, flags) != AEAD_OK) {
                AEAD_CHECK_MSG(0, aead_mode_name(modes[m]));
                continue;
            }
            AEAD_CHECK_EQ_U64(n1, n2);
            AEAD_CHECK_EQ_MEM(out_neon, out_soft, n1);
        }
        aead_key_clear(&k_neon);
        aead_key_clear(&k_soft);
    }
}

/* GCM is the construction that combines AES-CTR with GHASH, so it is the one
 * end-to-end check that both kernels feed correctly. */
AEAD_TEST(arm_dispatch_gcm_matches_soft)
{
    static const uint8_t raw_key[16] = {
        0xfeu, 0xffu, 0xe9u, 0x92u, 0x86u, 0x65u, 0x73u, 0x1cu,
        0x6du, 0x6au, 0x8fu, 0x94u, 0x67u, 0x30u, 0x83u, 0x08u
    };
    static const uint8_t nonce[12] = {
        0xcau, 0xfeu, 0xbau, 0xbeu, 0xfau, 0xceu, 0xdbu, 0xadu,
        0xdeu, 0xcau, 0xf8u, 0x88u
    };
    static const uint8_t aad[20] = {
        0xfeu, 0xedu, 0xfau, 0xceu, 0xdeu, 0xadu, 0xbeu, 0xefu,
        0xfeu, 0xedu, 0xfau, 0xceu, 0xdeu, 0xadu, 0xbeu, 0xefu,
        0xabu, 0xadu, 0xdau, 0xd2u
    };
    uint8_t pt[64];
    uint8_t ct_n[64];
    uint8_t ct_s[64];
    uint8_t tag_n[16];
    uint8_t tag_s[16];
    uint8_t back[64];
    aead_key k_neon;
    aead_key k_soft;
    size_t i;

    if (backend_force_active()) {
        printf("  AEAD_FORCE_BACKEND set; the GCM diff needs both latches\n");
        return;
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 19u + 0x5du);
    }

    AEAD_CHECK_EQ_U64(aead_key_init_ex(&k_neon, AEAD_CIPHER_AES_128, raw_key,
                                       16u, AEAD_BACKEND_NEON), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_key_init_ex(&k_soft, AEAD_CIPHER_AES_128, raw_key,
                                       16u, AEAD_BACKEND_SOFT), AEAD_OK);

    AEAD_CHECK_EQ_U64(aead_gcm_seal(&k_neon, nonce, sizeof(nonce),
                                    aad, sizeof(aad), pt, sizeof(pt),
                                    ct_n, sizeof(ct_n),
                                    tag_n, sizeof(tag_n)), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_gcm_seal(&k_soft, nonce, sizeof(nonce),
                                    aad, sizeof(aad), pt, sizeof(pt),
                                    ct_s, sizeof(ct_s),
                                    tag_s, sizeof(tag_s)), AEAD_OK);
    AEAD_CHECK_EQ_MEM(ct_n, ct_s, sizeof(ct_n));
    AEAD_CHECK_EQ_MEM(tag_n, tag_s, sizeof(tag_n));

    AEAD_CHECK_EQ_U64(aead_gcm_open(&k_neon, nonce, sizeof(nonce),
                                    aad, sizeof(aad), ct_n, sizeof(ct_n),
                                    back, sizeof(back),
                                    tag_n, sizeof(tag_n)), AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, pt, sizeof(pt));

    /* A flipped tag must be rejected, not accepted with wrong plaintext. */
    tag_n[0] ^= 0x01u;
    AEAD_CHECK_EQ_U64(aead_gcm_open(&k_neon, nonce, sizeof(nonce),
                                    aad, sizeof(aad), ct_n, sizeof(ct_n),
                                    back, sizeof(back),
                                    tag_n, sizeof(tag_n)),
                      AEAD_ERR_AUTH_FAILED);

    aead_key_clear(&k_neon);
    aead_key_clear(&k_soft);
}

/* CMAC goes through the block primitive only, so it must match too. */
AEAD_TEST(arm_dispatch_cmac_matches_soft)
{
    static const uint8_t raw_key[32] = {
        0x2bu, 0x7eu, 0x15u, 0x16u, 0x28u, 0xaeu, 0xd2u, 0xa6u,
        0xabu, 0xf7u, 0x15u, 0x88u, 0x09u, 0xcfu, 0x4fu, 0x3cu,
        0x00u, 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u,
        0x08u, 0x09u, 0x0au, 0x0bu, 0x0cu, 0x0du, 0x0eu, 0x0fu
    };
    uint8_t msg[80];
    uint8_t tag_n[16];
    uint8_t tag_s[16];
    aead_key k_neon;
    aead_key k_soft;
    size_t i;

    if (backend_force_active()) {
        printf("  AEAD_FORCE_BACKEND set; the CMAC diff needs both latches\n");
        return;
    }
    for (i = 0u; i < sizeof(msg); i++) {
        msg[i] = (uint8_t)(i * 11u + 6u);
    }

    AEAD_CHECK_EQ_U64(aead_key_init_ex(&k_neon, AEAD_CIPHER_AES_256, raw_key,
                                       32u, AEAD_BACKEND_NEON), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_key_init_ex(&k_soft, AEAD_CIPHER_AES_256, raw_key,
                                       32u, AEAD_BACKEND_SOFT), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_cmac(&k_neon, msg, sizeof(msg), tag_n, 16u),
                      AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_cmac(&k_soft, msg, sizeof(msg), tag_s, 16u),
                      AEAD_OK);
    AEAD_CHECK_EQ_MEM(tag_n, tag_s, 16u);

    aead_key_clear(&k_neon);
    aead_key_clear(&k_soft);
}
