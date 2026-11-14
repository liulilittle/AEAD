/*
 * test_aead_backend_parity.c -- every AEAD entry point must produce identical
 * bytes on every accelerated backend and on the portable one.
 *
 * Why this file exists: `tests/aead/test_key_fixture.h` builds keys with
 * `aead_hdr_init(..., AEAD_BACKEND_SOFT, ...)`, so every other AEAD test in
 * this directory is pinned to the portable backend no matter what
 * `aead_backend_force()` selects.  That made the mode layer's accelerated
 * paths unreachable from the suite: a deliberate one-block counter error in the
 * fused AES-GCM kernel passed all 51 ctest targets (discover D-2026-10-22-65).
 *
 * This test builds keys with `aead_key_init()`, which latches the backend the
 * caller forced, and compares each backend against the portable result.  Sizes
 * are chosen to cross the bulk thresholds: 1024 bytes is the fused AES-GCM
 * group, 256/512 are the CCM and CTR batch sizes, and the odd sizes around them
 * exercise the tail handoff.
 *
 * This is a parity test, not a KAT: the absolute correctness of each mode is
 * established by its own KAT file.  What this adds is that the accelerated code
 * computes the same thing as the reference on the same inputs.
 *
 * The round-trip half (added after the fused AES-GCM kernel's decrypt branch was
 * found to have no coverage at all) does three things per size and backend:
 *   1. seal on the portable backend, then open on this backend -- the plaintext
 *      must come back byte-identical;
 *   2. open in place (out == in) -- the fused decrypt path reads the ciphertext
 *      to fold it into GHASH and then overwrites the same buffer, so aliasing is
 *      the case most likely to be wrong;
 *   3. flip one ciphertext bit and confirm the tag check rejects it.  Without
 *      this, an open() that returns early would look like a fast success.
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_modes_internal.h"

#include <aead/aead.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define PARITY_MAX 16640u

static uint8_t g_pt[PARITY_MAX];
static uint8_t g_ref[PARITY_MAX];
static uint8_t g_got[PARITY_MAX];
static uint8_t g_ct[PARITY_MAX];
static uint8_t g_pt_out[PARITY_MAX];
static uint8_t g_inplace[PARITY_MAX];
static uint8_t g_tamper[PARITY_MAX];
static uint8_t g_aad[32];
static uint8_t g_ref_tag[16];
static uint8_t g_got_tag[16];

typedef aead_status (*parity_seal_fn)(const aead_key *k,
                                      const uint8_t *nonce, size_t nonce_len,
                                      const uint8_t *aad, size_t aad_len,
                                      const uint8_t *pt, size_t pt_len,
                                      uint8_t *out, size_t out_cap,
                                      uint8_t *tag, size_t tag_len);

typedef aead_status (*parity_open_fn)(const aead_key *k,
                                      const uint8_t *nonce, size_t nonce_len,
                                      const uint8_t *aad, size_t aad_len,
                                      const uint8_t *in, size_t in_len,
                                      uint8_t *out, size_t out_cap,
                                      const uint8_t *tag, size_t tag_len);

static const size_t g_sizes[] = {
    0u, 1u, 15u, 16u, 17u, 63u, 64u, 65u,
    255u, 256u, 257u, 511u, 512u, 513u,
    1023u, 1024u, 1025u, 2048u, 4096u, 4097u, 16384u, 16385u
};

/* Returns the number of backends that disagreed. */
static int parity_run(const char *name, parity_seal_fn fn, aead_cipher cipher,
                      const uint8_t *key, size_t key_len,
                      const uint8_t *nonce, size_t nonce_len, size_t tag_len)
{
    size_t si;
    int b;
    int bad = 0;
    int compared = 0;

    for (si = 0u; si < sizeof(g_sizes) / sizeof(g_sizes[0]); si++) {
        size_t n = g_sizes[si];
        aead_key k;
        aead_status st;

        /* Portable reference. */
        AEAD_CHECK(aead_backend_force(AEAD_BACKEND_SOFT) == AEAD_OK);
        AEAD_CHECK(aead_key_init(&k, cipher, key, key_len) == AEAD_OK);
        st = fn(&k, nonce, nonce_len, g_aad, sizeof(g_aad), g_pt, n, g_ref,
                sizeof(g_ref), g_ref_tag, tag_len);
        AEAD_CHECK(st == AEAD_OK);
        aead_key_clear(&k);
        if (st != AEAD_OK) {
            return 1;
        }

        for (b = 0; b < (int)AEAD_BACKEND_COUNT; b++) {
            aead_backend be = (aead_backend)b;

            if (aead_backend_compiled(be) == 0
                || aead_backend_available(be) == 0) {
                continue;
            }
            if (aead_backend_force(be) != AEAD_OK) {
                continue;
            }
            AEAD_CHECK(aead_key_init(&k, cipher, key, key_len) == AEAD_OK);
            memset(g_got, 0, sizeof(g_got));
            memset(g_got_tag, 0, sizeof(g_got_tag));
            st = fn(&k, nonce, nonce_len, g_aad, sizeof(g_aad), g_pt, n, g_got,
                    sizeof(g_got), g_got_tag, tag_len);
            AEAD_CHECK(st == AEAD_OK);
            if (st == AEAD_OK) {
                AEAD_CHECK_EQ_MEM(g_got, g_ref, n);
                AEAD_CHECK_EQ_MEM(g_got_tag, g_ref_tag, tag_len);
                if (memcmp(g_got, g_ref, n) != 0
                    || memcmp(g_got_tag, g_ref_tag, tag_len) != 0) {
                    bad++;
                    printf("    %s: %s disagrees at n=%u\n", name,
                           aead_backend_name(be), (unsigned)n);
                }
            } else {
                bad++;
            }
            aead_key_clear(&k);
            compared++;
        }
    }
    AEAD_CHECK(compared > 0);
    AEAD_CHECK(aead_backend_force(AEAD_BACKEND_AUTO) == AEAD_OK);
    return bad;
}

/*
 * Round-trip half: seal on the portable backend, then open on every backend,
 * including in place, and confirm tampering is rejected.
 *
 * `g_ct` holds the reference ciphertext so each backend decrypts the same bytes;
 * `g_pt_out` is a separate output buffer, and `g_inplace` is used for the
 * out == in case.
 */
static int parity_roundtrip(const char *name, parity_seal_fn seal,
                            parity_open_fn open,
                            aead_cipher cipher,
                            const uint8_t *key, size_t key_len,
                            const uint8_t *nonce, size_t nonce_len,
                            size_t tag_len)
{
    size_t si;
    int b;
    int bad = 0;
    int compared = 0;

    for (si = 0u; si < sizeof(g_sizes) / sizeof(g_sizes[0]); si++) {
        size_t n = g_sizes[si];
        aead_key k;
        aead_status st;

        /* Reference ciphertext + tag from the portable backend. */
        AEAD_CHECK(aead_backend_force(AEAD_BACKEND_SOFT) == AEAD_OK);
        AEAD_CHECK(aead_key_init(&k, cipher, key, key_len) == AEAD_OK);
        memset(g_ct, 0, sizeof(g_ct));
        st = seal(&k, nonce, nonce_len, g_aad, sizeof(g_aad), g_pt, n,
                  g_ct, sizeof(g_ct), g_ref_tag, tag_len);
        AEAD_CHECK(st == AEAD_OK);
        aead_key_clear(&k);
        if (st != AEAD_OK) {
            return 1;
        }

        for (b = 0; b < (int)AEAD_BACKEND_COUNT; b++) {
            aead_backend be = (aead_backend)b;

            if (aead_backend_compiled(be) == 0
                || aead_backend_available(be) == 0) {
                continue;
            }
            if (aead_backend_force(be) != AEAD_OK) {
                continue;
            }
            AEAD_CHECK(aead_key_init(&k, cipher, key, key_len) == AEAD_OK);

            /* 1. Separate output buffer. */
            memset(g_pt_out, 0xA5, sizeof(g_pt_out));
            st = open(&k, nonce, nonce_len, g_aad, sizeof(g_aad), g_ct, n,
                      g_pt_out, sizeof(g_pt_out), g_ref_tag, tag_len);
            AEAD_CHECK(st == AEAD_OK);
            if (st != AEAD_OK || memcmp(g_pt_out, g_pt, n) != 0) {
                bad++;
                printf("    %s: %s round-trip FAIL at n=%u (st=%d)\n", name,
                       aead_backend_name(be), (unsigned)n, (int)st);
            }

            /* 2. In place: out == in. */
            memcpy(g_inplace, g_ct, n);
            st = open(&k, nonce, nonce_len, g_aad, sizeof(g_aad), g_inplace, n,
                      g_inplace, sizeof(g_inplace), g_ref_tag, tag_len);
            AEAD_CHECK(st == AEAD_OK);
            if (st != AEAD_OK || memcmp(g_inplace, g_pt, n) != 0) {
                bad++;
                printf("    %s: %s in-place FAIL at n=%u (st=%d)\n", name,
                       aead_backend_name(be), (unsigned)n, (int)st);
            }

            /* 3. Tampered ciphertext must be rejected (skip n == 0: nothing to
             *    flip, and the tag still covers AAD). */
            if (n != 0u) {
                memcpy(g_tamper, g_ct, n);
                g_tamper[n / 2u] ^= 0x01u;
                st = open(&k, nonce, nonce_len, g_aad, sizeof(g_aad),
                          g_tamper, n, g_pt_out, sizeof(g_pt_out),
                          g_ref_tag, tag_len);
                AEAD_CHECK(st != AEAD_OK);
                if (st == AEAD_OK) {
                    bad++;
                    printf("    %s: %s ACCEPTED tampered ciphertext at n=%u\n",
                           name, aead_backend_name(be), (unsigned)n);
                }
            }

            aead_key_clear(&k);
            compared++;
        }
    }
    AEAD_CHECK(compared > 0);
    AEAD_CHECK(aead_backend_force(AEAD_BACKEND_AUTO) == AEAD_OK);
    return bad;
}

/*
 * ChaCha20-Poly1305 parity.
 *
 * This mode takes a raw 32-byte key rather than an aead_key (ChaCha20 has no
 * key schedule), so it is not reachable through the aead_key-based helpers
 * above; it gets its own loop.  The in-place half is the important one: the
 * vector ChaCha20 kernels fold the plaintext into `out` after writing their
 * keystream, so with out == in a kernel that stores the keystream to `out`
 * first reads it back as the plaintext and emits zeros (SP4 D1).  The one-shot
 * test in test_aead_ccp.c only aliases 64 bytes, which is below the 256-byte
 * four-block threshold, so this loop is what reaches the bulk kernel.
 */
static int parity_ccp(const char *name, const uint8_t *nonce, size_t nonce_len)
{
    static const uint8_t key32[32] = {
        0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27,
        0x28, 0x29, 0x2a, 0x2b, 0x2c, 0x2d, 0x2e, 0x2f,
        0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37,
        0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f
    };
    size_t si;
    int b;
    int bad = 0;
    int compared = 0;

    for (si = 0u; si < sizeof(g_sizes) / sizeof(g_sizes[0]); si++) {
        size_t n = g_sizes[si];

        /* Reference ciphertext + tag from the portable backend. */
        AEAD_CHECK(aead_backend_force(AEAD_BACKEND_SOFT) == AEAD_OK);
        memset(g_ref, 0, sizeof(g_ref));
        memset(g_ref_tag, 0, sizeof(g_ref_tag));
        AEAD_CHECK(aead_chacha20_poly1305_seal(key32, nonce, nonce_len,
                                               g_aad, sizeof(g_aad), g_pt, n,
                                               g_ref, sizeof(g_ref), g_ref_tag,
                                               16u) == AEAD_OK);

        for (b = 0; b < (int)AEAD_BACKEND_COUNT; b++) {
            aead_backend be = (aead_backend)b;

            if (aead_backend_compiled(be) == 0
                || aead_backend_available(be) == 0) {
                continue;
            }
            if (aead_backend_force(be) != AEAD_OK) {
                continue;
            }

            /* 1. Separate output buffer. */
            memset(g_got, 0, sizeof(g_got));
            memset(g_got_tag, 0, sizeof(g_got_tag));
            if (aead_chacha20_poly1305_seal(key32, nonce, nonce_len,
                                            g_aad, sizeof(g_aad), g_pt, n,
                                            g_got, sizeof(g_got), g_got_tag,
                                            16u) != AEAD_OK
                || memcmp(g_got, g_ref, n) != 0
                || memcmp(g_got_tag, g_ref_tag, 16u) != 0) {
                bad++;
                printf("    %s: %s seal disagrees at n=%u\n", name,
                       aead_backend_name(be), (unsigned)n);
            }

            /* 2. In place: out == in. */
            memcpy(g_inplace, g_ref, n);
            if (aead_chacha20_poly1305_open(key32, nonce, nonce_len,
                                            g_aad, sizeof(g_aad), g_inplace, n,
                                            g_inplace, sizeof(g_inplace),
                                            g_ref_tag, 16u) != AEAD_OK
                || memcmp(g_inplace, g_pt, n) != 0) {
                bad++;
                printf("    %s: %s in-place FAIL at n=%u\n", name,
                       aead_backend_name(be), (unsigned)n);
            }
            compared++;
        }
    }
    AEAD_CHECK(compared > 0);
    AEAD_CHECK(aead_backend_force(AEAD_BACKEND_AUTO) == AEAD_OK);
    return bad;
}

/*
 * SIV / GCM-SIV parity.
 *
 * These two are one-shot only and their mode logic is portable today (they call
 * the soft block kernels directly), but aead_siv_key_init_ex() latches a
 * concrete backend in the key header.  This loop proves that forcing any
 * backend still yields the same bytes, which is the property that would break
 * the day the mode is wired through the backend table.  It also makes the
 * "every mode" claim of this file literally true.
 */
typedef aead_status (*siv_seal_fn)(const aead_siv_key *k,
                                   const uint8_t *nonce, size_t nonce_len,
                                   const uint8_t *aad, size_t aad_len,
                                   const uint8_t *pt, size_t pt_len,
                                   uint8_t *out, size_t out_cap,
                                   uint8_t *tag, size_t tag_len);
typedef aead_status (*siv_open_fn)(const aead_siv_key *k,
                                   const uint8_t *nonce, size_t nonce_len,
                                   const uint8_t *aad, size_t aad_len,
                                   const uint8_t *in, size_t in_len,
                                   uint8_t *out, size_t out_cap,
                                   const uint8_t *tag, size_t tag_len);

static int parity_siv(const char *name, siv_seal_fn seal, siv_open_fn open,
                      aead_cipher cipher, const uint8_t *key, size_t key_len,
                      const uint8_t *nonce, size_t nonce_len)
{
    size_t si;
    int b;
    int bad = 0;
    int compared = 0;

    for (si = 0u; si < sizeof(g_sizes) / sizeof(g_sizes[0]); si++) {
        size_t n = g_sizes[si];
        aead_siv_key sk;
        aead_status st;

        AEAD_CHECK(aead_backend_force(AEAD_BACKEND_SOFT) == AEAD_OK);
        AEAD_CHECK(aead_siv_key_init(&sk, cipher, key, key_len) == AEAD_OK);
        memset(g_ref, 0, sizeof(g_ref));
        memset(g_ref_tag, 0, sizeof(g_ref_tag));
        st = seal(&sk, nonce, nonce_len, g_aad, sizeof(g_aad), g_pt, n, g_ref,
                  sizeof(g_ref), g_ref_tag, 16u);
        AEAD_CHECK(st == AEAD_OK);
        aead_siv_key_clear(&sk);
        if (st != AEAD_OK) {
            return 1;
        }

        for (b = 0; b < (int)AEAD_BACKEND_COUNT; b++) {
            aead_backend be = (aead_backend)b;

            if (aead_backend_compiled(be) == 0
                || aead_backend_available(be) == 0) {
                continue;
            }
            if (aead_backend_force(be) != AEAD_OK) {
                continue;
            }
            if (aead_siv_key_init_ex(&sk, cipher, key, key_len, be) != AEAD_OK) {
                continue;
            }
            memset(g_got, 0, sizeof(g_got));
            memset(g_got_tag, 0, sizeof(g_got_tag));
            st = seal(&sk, nonce, nonce_len, g_aad, sizeof(g_aad), g_pt, n,
                      g_got, sizeof(g_got), g_got_tag, 16u);
            AEAD_CHECK(st == AEAD_OK);
            if (st != AEAD_OK || memcmp(g_got, g_ref, n) != 0
                || memcmp(g_got_tag, g_ref_tag, 16u) != 0) {
                bad++;
                printf("    %s: %s seal disagrees at n=%u\n", name,
                       aead_backend_name(be), (unsigned)n);
            }
            memset(g_pt_out, 0xA5, sizeof(g_pt_out));
            st = open(&sk, nonce, nonce_len, g_aad, sizeof(g_aad), g_ref, n,
                      g_pt_out, sizeof(g_pt_out), g_ref_tag, 16u);
            AEAD_CHECK(st == AEAD_OK);
            if (st != AEAD_OK || memcmp(g_pt_out, g_pt, n) != 0) {
                bad++;
                printf("    %s: %s open FAIL at n=%u (st=%d)\n", name,
                       aead_backend_name(be), (unsigned)n, (int)st);
            }
            aead_siv_key_clear(&sk);
            compared++;
        }
    }
    AEAD_CHECK(compared > 0);
    AEAD_CHECK(aead_backend_force(AEAD_BACKEND_AUTO) == AEAD_OK);
    return bad;
}

AEAD_TEST(aead_backend_parity_all_modes)
{
    static const uint8_t key16[16] = {
        0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
        0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f
    };
    static const uint8_t nonce12[12] = {
        0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
        0x18, 0x19, 0x1a, 0x1b
    };
    /* CCM takes 7..13 byte nonces; 7 is the shortest (L = 8). */
    static const uint8_t nonce7[7] = { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07 };
    /* XChaCha20-Poly1305 selects on a 24-byte nonce. */
    static const uint8_t nonce24[24] = {
        0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47,
        0x48, 0x49, 0x4a, 0x4b, 0x4c, 0x4d, 0x4e, 0x4f,
        0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57
    };
    /* 2 x 16 bytes for the SIV/GCM-SIV two-key contexts. */
    static const uint8_t siv_key32[32] = {
        0x2b, 0x7e, 0x15, 0x16, 0x28, 0xae, 0xd2, 0xa6,
        0xab, 0xf7, 0x15, 0x88, 0x09, 0xcf, 0x4f, 0x3c,
        0x76, 0x2e, 0x71, 0x60, 0xf3, 0x8b, 0x4d, 0xa5,
        0x6a, 0x78, 0x4d, 0x30, 0x31, 0x8e, 0x2f, 0x10
    };
    size_t i;
    int bad = 0;

    for (i = 0u; i < PARITY_MAX; i++) {
        g_pt[i] = (uint8_t)(i * 23u + 7u);
    }
    for (i = 0u; i < sizeof(g_aad); i++) {
        g_aad[i] = (uint8_t)(i * 3u + 1u);
    }

    bad += parity_run("AES-GCM", aead_gcm_seal, AEAD_CIPHER_AES_128,
                      key16, 16u, nonce12, 12u, 16u);
    bad += parity_run("AES-CCM", aead_ccm_seal, AEAD_CIPHER_AES_128,
                      key16, 16u, nonce7, 7u, 16u);
    bad += parity_run("AES-EAX", aead_eax_seal, AEAD_CIPHER_AES_128,
                      key16, 16u, nonce12, 12u, 16u);
    bad += parity_run("AES-OCB", aead_ocb_seal, AEAD_CIPHER_AES_128,
                      key16, 16u, nonce12, 12u, 16u);
    /*
     * SM4-GCM / SM4-CCM.  These were the only modes with a backend-specific
     * kernel that this file did not reach: the GFNI table's SM4 CTR
     * (src/x86/sm4_gfni.c, aead_sm4_gfni_ctr) is selected only when a
     * GFNI-latched key drives GCM's bulk path, and every other AEAD test pins
     * the soft backend through tests/aead/test_key_fixture.h.  A one-byte error
     * in that kernel therefore passed the whole suite.
     */
    bad += parity_run("SM4-GCM", aead_sm4_gcm_seal, AEAD_CIPHER_SM4,
                      key16, 16u, nonce12, 12u, 16u);
    bad += parity_run("SM4-CCM", aead_sm4_ccm_seal, AEAD_CIPHER_SM4,
                      key16, 16u, nonce7, 7u, 16u);

    /*
     * Round-trip half.  The fused AES-GCM kernel has a distinct decrypt branch
     * (it folds the ciphertext into GHASH before overwriting it, so `in == out`
     * is safe), and before this existed that branch had no accelerated-backend
     * coverage at all: the seal-only parity test never called open().
     */
    bad += parity_roundtrip("AES-GCM", aead_gcm_seal, aead_gcm_open,
                            AEAD_CIPHER_AES_128, key16, 16u, nonce12, 12u, 16u);
    bad += parity_roundtrip("AES-CCM", aead_ccm_seal, aead_ccm_open,
                            AEAD_CIPHER_AES_128, key16, 16u, nonce7, 7u, 16u);
    bad += parity_roundtrip("AES-EAX", aead_eax_seal, aead_eax_open,
                            AEAD_CIPHER_AES_128, key16, 16u, nonce12, 12u, 16u);
    bad += parity_roundtrip("AES-OCB", aead_ocb_seal, aead_ocb_open,
                            AEAD_CIPHER_AES_128, key16, 16u, nonce12, 12u, 16u);
    bad += parity_roundtrip("SM4-GCM", aead_sm4_gcm_seal, aead_sm4_gcm_open,
                            AEAD_CIPHER_SM4, key16, 16u, nonce12, 12u, 16u);
    bad += parity_roundtrip("SM4-CCM", aead_sm4_ccm_seal, aead_sm4_ccm_open,
                            AEAD_CIPHER_SM4, key16, 16u, nonce7, 7u, 16u);
    /*
     * SIV / GCM-SIV are one-shot only; parity_siv() proves that latching any
     * backend in the key header still yields the portable bytes.
     */
    bad += parity_siv("AES-128-SIV", aead_siv_seal, aead_siv_open,
                      AEAD_CIPHER_AES_128, siv_key32, 32u, nonce12, 12u);
    bad += parity_siv("AES-128-GCM-SIV", aead_gcm_siv_seal, aead_gcm_siv_open,
                      AEAD_CIPHER_AES_128, siv_key32, 32u, nonce12, 12u);
    /*
     * ChaCha20-Poly1305 has a raw-key interface, so it is not in the
     * aead_key-based loops above; its own loop adds the in-place half that
     * reaches the vector ChaCha20 bulk kernel (see parity_ccp).  The 24-byte
     * nonce selects XChaCha20-Poly1305, whose HChaCha20 subkey path is a
     * distinct branch of ccp_start().
     */
    bad += parity_ccp("ChaCha20-Poly1305", nonce12, 12u);
    bad += parity_ccp("XChaCha20-Poly1305", nonce24, 24u);

    AEAD_CHECK_EQ_U64((uint64_t)bad, 0u);
}
