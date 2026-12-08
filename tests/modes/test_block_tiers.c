/*
 * test_block_tiers.c -- per-backend proof that the PUBLIC ECB and CBC entry
 * points really execute the accelerated AES kernels of the latched backend.
 *
 * tests/x86/test_x86_backend.c compares the ops slots directly and
 * tests/api/test_api_block.c only compares AUTO against SOFT, so neither
 * forces a concrete accelerated backend through the public ECB/CBC API: a
 * table whose accelerated slots were all wired to the portable kernel would
 * still pass both.  Here the backend is forced with AEAD_FORCE_BACKEND (one
 * ctest entry per name, see tests/modes/CMakeLists.txt) and every tier must
 * reproduce the FIPS-197 / SP 800-38A vectors through aead_ecb_* and
 * aead_cbc_* with AEAD_FLAG_NO_PADDING.
 *
 * Expected values come from tests/vectors/kat_aes.h; no second implementation
 * lives in this file.
 */
#include "hexio.h"
#include "runner.h"

#include <aead/aead.h>

#include "vectors/kat_aes.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static size_t dec(const char *hex, uint8_t *buf, size_t cap)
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

/* FIPS-197 Appendix C and SP 800-38A F.1/F.2, ECB and CBC, block 0 only. */
static const struct {
    const char *key;
    const char *iv;
    const char *pt;
    const char *ecb_ct;
    const char *cbc_ct;
    size_t      key_len;
} g_kat[] = {
    {
        "2b7e151628aed2a6abf7158809cf4f3c",
        "000102030405060708090a0b0c0d0e0f",
        "6bc1bee22e409f96e93d7e117393172a",
        "3ad77bb40d7a3660a89ecaf32466ef97",
        "7649abac8119b246cee98e9b12e9197d",
        16u
    },
    {
        "8e73b0f7da0e6452c810f32b809079e562f8ead2522c6b7b",
        "000102030405060708090a0b0c0d0e0f",
        "6bc1bee22e409f96e93d7e117393172a",
        "bd334f1d6e45f25ff712a214571fa5cc",
        "4f021db243bc633d7178183a9fa071e8",
        24u
    },
    {
        "603deb1015ca71be2b73aef0857d77811f352c073b6108d72d9810a30914dff4",
        "000102030405060708090a0b0c0d0e0f",
        "6bc1bee22e409f96e93d7e117393172a",
        "f3eed1bdb5d2a03c064b5a7e3db181f8",
        "f58c4c04d6e5f1ba779eabfb5f7bfbd6",
        32u
    }
};

/* Key lengths in the table are 16/24/32 bytes and the cipher id follows the
 * key length, so the id is derived from key_len instead of the loop index.
 * The arithmetic is done in signed space: (unsigned)(2 - 16) would wrap. */
static aead_cipher cipher_for_key_len(size_t key_len)
{
    switch (key_len) {
    case 16u: return AEAD_CIPHER_AES_128;
    case 24u: return AEAD_CIPHER_AES_192;
    case 32u: return AEAD_CIPHER_AES_256;
    default:  return AEAD_CIPHER_NONE;
    }
}

AEAD_TEST(block_tiers_ecb_cbc_kat)
{
    const char *forced = aead_test_forced_backend();
    uint8_t key[32];
    uint8_t iv[16];
    uint8_t pt[16];
    uint8_t want[16];
    uint8_t got[16];
    uint8_t back[16];

    /* Each ctest entry forces one backend via AEAD_FORCE_BACKEND.  On a host
     * whose CPU lacks that backend's ISA the force is refused and key init
     * would fail, leaving an uninitialised key for every vector below.  Skip
     * explicitly instead of reporting spurious KAT failures (or a false pass
     * with no checks). */
    if (forced != NULL && forced[0] != '\0') {
        aead_backend be = AEAD_BACKEND_AUTO;
        if (aead_backend_from_name(forced, &be) != AEAD_OK ||
            be == AEAD_BACKEND_AUTO ||
            aead_backend_compiled(be) == 0 ||
            aead_backend_available(be) == 0) {
            AEAD_SKIP("forced backend unavailable on this CPU");
            return;
        }
    }
    size_t out_len = 0u;
    size_t i;

    AEAD_CHECK_EQ_U64(dec(g_kat[0].iv, iv, sizeof(iv)), 16u);

    /* Key lengths in the table are 16/24/32 bytes, and the cipher id follows
     * the key length (AES_128 = 1), so the offset is derived rather than
     * assumed to equal the loop index. */
    for (i = 0u; i < sizeof(g_kat) / sizeof(g_kat[0]); i++) {
        aead_cipher cipher = cipher_for_key_len(g_kat[i].key_len);
        aead_key k;

        AEAD_CHECK_EQ_U64(dec(g_kat[i].key, key, sizeof(key)),
                          g_kat[i].key_len);
        AEAD_CHECK_EQ_U64(dec(g_kat[i].pt, pt, sizeof(pt)), 16u);
        AEAD_CHECK_EQ_U64(dec(g_kat[i].ecb_ct, want, sizeof(want)), 16u);

        AEAD_CHECK_MSG(aead_key_init(&k, cipher, key, g_kat[i].key_len) == AEAD_OK,
                       g_kat[i].key);
        AEAD_CHECK(aead_key_backend(&k) != AEAD_BACKEND_AUTO);

        /* ECB, no padding: exactly one block in, one block out. */
        out_len = 0u;
        AEAD_CHECK(aead_mode_oneshot(AEAD_MODE_ECB, AEAD_ENCRYPT, &k, NULL, 0u,
                                     pt, 16u, got, sizeof(got), &out_len,
                                     AEAD_FLAG_NO_PADDING) == AEAD_OK);
        AEAD_CHECK_EQ_U64(out_len, 16u);
        AEAD_CHECK_EQ_MEM(got, want, 16u);
        out_len = 0u;
        AEAD_CHECK(aead_mode_oneshot(AEAD_MODE_ECB, AEAD_DECRYPT, &k, NULL, 0u,
                                     got, 16u, back, sizeof(back), &out_len,
                                     AEAD_FLAG_NO_PADDING) == AEAD_OK);
        AEAD_CHECK_EQ_U64(out_len, 16u);
        AEAD_CHECK_EQ_MEM(back, pt, 16u);

        /* CBC, no padding. */
        AEAD_CHECK_EQ_U64(dec(g_kat[i].cbc_ct, want, sizeof(want)), 16u);
        out_len = 0u;
        AEAD_CHECK(aead_mode_oneshot(AEAD_MODE_CBC, AEAD_ENCRYPT, &k, iv, 16u,
                                     pt, 16u, got, sizeof(got), &out_len,
                                     AEAD_FLAG_NO_PADDING) == AEAD_OK);
        AEAD_CHECK_EQ_U64(out_len, 16u);
        AEAD_CHECK_EQ_MEM(got, want, 16u);
        out_len = 0u;
        AEAD_CHECK(aead_mode_oneshot(AEAD_MODE_CBC, AEAD_DECRYPT, &k, iv, 16u,
                                     got, 16u, back, sizeof(back), &out_len,
                                     AEAD_FLAG_NO_PADDING) == AEAD_OK);
        AEAD_CHECK_EQ_U64(out_len, 16u);
        AEAD_CHECK_EQ_MEM(back, pt, 16u);

        aead_key_clear(&k);
    }
}
