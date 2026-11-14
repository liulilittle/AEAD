/*
 * test_api_sivkey.c -- aead_siv_key_init/_ex/_clear.
 *
 * The key context is exercised through aead_siv_seal/open, so the test proves
 * the 832-byte layout is what the SIV construction actually consumes, not just
 * that a header was written.  RFC 5297 A.1 (deterministic SIV) is the vector.
 */
#include "runner.h"
#include "hexio.h"

#include <aead/aead.h>

#include "vectors/kat_siv.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define BUF 256u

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

AEAD_TEST(api_siv_key_rfc5297)
{
    uint8_t key[64];
    uint8_t pt[BUF];
    uint8_t aad[BUF];
    uint8_t want[BUF];
    uint8_t tag[16];
    uint8_t out[BUF];
    uint8_t back[BUF];
    size_t klen;
    size_t plen;
    size_t clen;
    size_t aad_len;
    aead_siv_key sk;
    int i;
    int checked = 0;

    for (i = 0; i < KAT_SIV_COUNT; i++) {
        const kat_siv_t *v = &kat_siv[i];
        aead_cipher cipher;
        uint8_t got_tag[16];
        uint8_t bad[16];

        if (v->iv[0] != '\0' || v->aad2[0] != '\0') {
            /* Only the single-AD / deterministic rows are reachable through
             * the 11-argument public form (see src/aead/CONTRACT_NOTES.md). */
            continue;
        }
        klen = dec(v->key, key, sizeof(key));
        plen = dec(v->pt, pt, sizeof(pt));
        clen = dec(v->ct, want, sizeof(want));
        aad_len = dec(v->aad, aad, sizeof(aad));
        if (klen != 32u && klen != 48u && klen != 64u) {
            continue;
        }
        if (plen == (size_t)-1 || clen != plen || aad_len == (size_t)-1 ||
            dec(v->tag, tag, sizeof(tag)) != 16u) {
            continue;
        }
        cipher = klen == 32u ? AEAD_CIPHER_AES_128
               : klen == 48u ? AEAD_CIPHER_AES_192
                             : AEAD_CIPHER_AES_256;
        AEAD_CHECK_MSG(aead_siv_key_init(&sk, cipher, key, klen) == AEAD_OK,
                       v->id);

        memset(out, 0, sizeof(out));
        memset(back, 0, sizeof(back));
        AEAD_CHECK_MSG(aead_siv_seal(&sk, NULL, 0u,
                                     aad_len == 0u ? NULL : aad, aad_len,
                                     plen == 0u ? NULL : pt, plen, out,
                                     sizeof(out), got_tag, 16u) == AEAD_OK,
                       v->id);
        AEAD_CHECK_MSG(memcmp(out, want, clen) == 0, v->id);
        AEAD_CHECK_MSG(memcmp(got_tag, tag, 16u) == 0, v->id);
        AEAD_CHECK_MSG(aead_siv_open(&sk, NULL, 0u,
                                     aad_len == 0u ? NULL : aad, aad_len,
                                     want, clen, back, sizeof(back), tag, 16u)
                       == AEAD_OK, v->id);
        AEAD_CHECK_MSG(memcmp(back, pt, plen) == 0, v->id);

        /* A tampered tag must be refused. */
        memcpy(bad, tag, 16u);
        bad[0] ^= 0x01u;
        AEAD_CHECK(aead_siv_open(&sk, NULL, 0u,
                                 aad_len == 0u ? NULL : aad, aad_len,
                                 want, clen, back, sizeof(back), bad, 16u)
                   == AEAD_ERR_AUTH_FAILED);
        aead_siv_key_clear(&sk);
        checked++;
    }
    AEAD_CHECK(checked > 0);
}

AEAD_TEST(api_siv_key_explicit_backend)
{
    uint8_t key[32];
    uint8_t pt[16];
    uint8_t tag_a[16];
    uint8_t tag_b[16];
    uint8_t out_a[16];
    uint8_t out_b[16];
    aead_siv_key sk;
    size_t i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(0x40u + i);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(0x10u + i);
    }

    AEAD_CHECK(aead_siv_key_init(&sk, AEAD_CIPHER_AES_128, key, 32u)
               == AEAD_OK);
    AEAD_CHECK(aead_siv_seal(&sk, NULL, 0u, NULL, 0u, pt, 16u, out_a,
                             sizeof(out_a), tag_a, 16u) == AEAD_OK);
    aead_siv_key_clear(&sk);

    AEAD_CHECK(aead_siv_key_init_ex(&sk, AEAD_CIPHER_AES_128, key, 32u,
                                    AEAD_BACKEND_SOFT) == AEAD_OK);
    AEAD_CHECK(aead_siv_seal(&sk, NULL, 0u, NULL, 0u, pt, 16u, out_b,
                             sizeof(out_b), tag_b, 16u) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(out_a, out_b, 16u);
    AEAD_CHECK_EQ_MEM(tag_a, tag_b, 16u);
    aead_siv_key_clear(&sk);

    /* The two halves must be independent: swapping them changes the result. */
    {
        uint8_t swapped[32];

        memcpy(swapped, key + 16, 16u);
        memcpy(swapped + 16, key, 16u);
        AEAD_CHECK(aead_siv_key_init(&sk, AEAD_CIPHER_AES_128, swapped, 32u)
                   == AEAD_OK);
        AEAD_CHECK(aead_siv_seal(&sk, NULL, 0u, NULL, 0u, pt, 16u, out_b,
                                 sizeof(out_b), tag_b, 16u) == AEAD_OK);
        AEAD_CHECK(memcmp(tag_a, tag_b, 16u) != 0);
        aead_siv_key_clear(&sk);
    }
}

AEAD_TEST(api_siv_key_errors)
{
    uint8_t key[64];
    aead_siv_key sk;

    memset(key, 0x55, sizeof(key));

    AEAD_CHECK(aead_siv_key_init(NULL, AEAD_CIPHER_AES_128, key, 32u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_siv_key_init(&sk, AEAD_CIPHER_AES_128, NULL, 32u)
               == AEAD_ERR_NULL_PTR);
    /* key_len must be exactly twice the cipher's key size. */
    AEAD_CHECK(aead_siv_key_init(&sk, AEAD_CIPHER_AES_128, key, 16u)
               == AEAD_ERR_KEY_LEN);
    AEAD_CHECK(aead_siv_key_init(&sk, AEAD_CIPHER_AES_128, key, 64u)
               == AEAD_ERR_KEY_LEN);
    AEAD_CHECK(aead_siv_key_init(&sk, AEAD_CIPHER_AES_192, key, 32u)
               == AEAD_ERR_KEY_LEN);
    AEAD_CHECK(aead_siv_key_init(&sk, AEAD_CIPHER_AES_256, key, 32u)
               == AEAD_ERR_KEY_LEN);
    /* SM4 has no standardised SIV. */
    AEAD_CHECK(aead_siv_key_init(&sk, AEAD_CIPHER_SM4, key, 32u)
               == AEAD_ERR_NOT_SUPPORTED);
    /* NONE / out of range. */
    AEAD_CHECK(aead_siv_key_init(&sk, AEAD_CIPHER_NONE, key, 32u)
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_siv_key_init(&sk, (aead_cipher)99, key, 32u)
               == AEAD_ERR_INVALID_ARG);
    /*
     * An unusable explicit backend is refused, not silently downgraded.  Use a
     * backend that is absent from this build by construction (NEON is
     * AArch64-only, GFNI is x86-only), so the expectation is stable: the
     * error is NOT_SUPPORTED.  A compiled-but-not-runnable backend is a
     * different case (BACKEND_UNAVAILABLE) and is checked separately below.
     */
    {
#if defined(AEAD_ARCH_X86_64)
        const aead_backend absent = AEAD_BACKEND_NEON;
#else
        const aead_backend absent = AEAD_BACKEND_GFNI;
#endif
        static const aead_backend ids[] = {
            AEAD_BACKEND_AESNI, AEAD_BACKEND_AVX2, AEAD_BACKEND_VAES,
            AEAD_BACKEND_AVX512, AEAD_BACKEND_GFNI, AEAD_BACKEND_NEON
        };
        size_t j;

        AEAD_CHECK_MSG(aead_backend_compiled(absent) == 0,
                       "the chosen backend must be absent in this build");
        AEAD_CHECK(aead_siv_key_init_ex(&sk, AEAD_CIPHER_AES_128, key, 32u,
                                        absent) == AEAD_ERR_NOT_SUPPORTED);
        for (j = 0u; j < sizeof(ids) / sizeof(ids[0]); j++) {
            if (!aead_backend_compiled(ids[j]) ||
                aead_backend_available(ids[j])) {
                continue;
            }
            AEAD_CHECK(aead_siv_key_init_ex(&sk, AEAD_CIPHER_AES_128, key,
                                            32u, ids[j])
                       == AEAD_ERR_BACKEND_UNAVAILABLE);
        }
    }

    /* Valid sizes for every AES variant. */
    AEAD_CHECK(aead_siv_key_init(&sk, AEAD_CIPHER_AES_128, key, 32u)
               == AEAD_OK);
    aead_siv_key_clear(&sk);
    AEAD_CHECK(aead_siv_key_init(&sk, AEAD_CIPHER_AES_192, key, 48u)
               == AEAD_OK);
    aead_siv_key_clear(&sk);
    AEAD_CHECK(aead_siv_key_init(&sk, AEAD_CIPHER_AES_256, key, 64u)
               == AEAD_OK);
    aead_siv_key_clear(&sk);

    /* clear is NULL-safe and idempotent; a cleared context is unusable. */
    aead_siv_key_clear(NULL);
    aead_siv_key_clear(&sk);
    {
        uint8_t pt[16];
        uint8_t tag[16];
        uint8_t out[16];

        memset(pt, 0x01, sizeof(pt));
        AEAD_CHECK(aead_siv_seal(&sk, NULL, 0u, NULL, 0u, pt, 16u, out,
                                 sizeof(out), tag, 16u)
                   == AEAD_ERR_CTX_CORRUPT);
    }
}
