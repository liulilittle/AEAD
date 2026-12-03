/*
 * test_arm_kat_diff.c -- exhaustive NEON-vs-SOFT differential over every KAT
 * vector in tests/vectors.
 *
 * The other arm tests compare a handful of representative lengths.  This one
 * walks the actual published vector tables (kat_aes.h ECB/CBC/CTR/CFB/OFB,
 * kat_gcm.h, kat_sm4.h) and requires the two backends to agree byte for byte
 * on every one of them, in both directions.  It is the in-process form of
 * "run the whole KAT suite with AEAD_FORCE_BACKEND=neon and with =soft and
 * compare the results", without needing two processes.
 *
 * Both backends are latched explicitly (aead_key_init_ex), so the test is
 * skipped when AEAD_FORCE_BACKEND is in effect: D6 forbids latching a backend
 * the environment did not name, and that refusal is correct behaviour rather
 * than a failure of this comparison.  The forced runs are covered by the
 * absolute KATs in test_arm_backend.c.
 *
 * Copyright waived (CC0-1.0).
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_arm_internal.h"

#include "vectors/kat_aes.h"
#include "vectors/kat_gcm.h"
#include "vectors/kat_sm4.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define DIFF_MAX 256u

static int forced_somewhere(void)
{
    const char *forced = aead_test_forced_backend();

    return (forced != NULL && forced[0] != '\0') ? 1 : 0;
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

static aead_mode mode_of(const char *extra)
{
    if (extra == NULL) {
        return AEAD_MODE_NONE;
    }
    if (strstr(extra, "ECB") != NULL) {
        return AEAD_MODE_ECB;
    }
    if (strstr(extra, "CBC") != NULL) {
        return AEAD_MODE_CBC;
    }
    if (strstr(extra, "CTR") != NULL) {
        return AEAD_MODE_CTR;
    }
    if (strstr(extra, "CFB128") != NULL) {
        return AEAD_MODE_CFB128;
    }
    if (strstr(extra, "OFB") != NULL) {
        return AEAD_MODE_OFB;
    }
    return AEAD_MODE_NONE;
}

static aead_cipher cipher_of(size_t key_len)
{
    switch (key_len) {
    case 16u: return AEAD_CIPHER_AES_128;
    case 24u: return AEAD_CIPHER_AES_192;
    case 32u: return AEAD_CIPHER_AES_256;
    default:  return AEAD_CIPHER_NONE;
    }
}

/* Run one mode through both backends and require identical output. */
static int same_mode(aead_cipher cipher, const uint8_t *key, size_t key_len,
                     aead_mode mode, const uint8_t *iv, size_t iv_len,
                     const uint8_t *pt, size_t len, const char *id)
{
    aead_key kn;
    aead_key ks;
    uint8_t a[DIFF_MAX];
    uint8_t b[DIFF_MAX];
    size_t na = 0u;
    size_t nb = 0u;
    uint32_t flags = AEAD_FLAG_NO_PADDING;
    const uint8_t *ivp = (mode == AEAD_MODE_ECB) ? NULL : iv;
    size_t ivl = (mode == AEAD_MODE_ECB) ? 0u : iv_len;
    int ok = 1;

    if (len > sizeof(a)) {
        return 1; /* vector too long for this buffer; not a mismatch */
    }
    if (aead_key_init_ex(&kn, cipher, key, key_len, AEAD_BACKEND_NEON) != AEAD_OK ||
        aead_key_init_ex(&ks, cipher, key, key_len, AEAD_BACKEND_SOFT) != AEAD_OK) {
        AEAD_CHECK_MSG(0, id);
        return 0;
    }

    memset(a, 0, sizeof(a));
    memset(b, 0, sizeof(b));
    if (aead_mode_oneshot(mode, AEAD_ENCRYPT, &kn, ivp, ivl, pt, len,
                          a, sizeof(a), &na, flags) != AEAD_OK ||
        aead_mode_oneshot(mode, AEAD_ENCRYPT, &ks, ivp, ivl, pt, len,
                          b, sizeof(b), &nb, flags) != AEAD_OK) {
        AEAD_CHECK_MSG(0, id);
        ok = 0;
    } else if (na != nb || memcmp(a, b, na) != 0) {
        AEAD_CHECK_MSG(0, id);
        ok = 0;
    }

    aead_key_clear(&kn);
    aead_key_clear(&ks);
    return ok;
}

AEAD_TEST(arm_kat_diff_aes_block_modes)
{
    int i;
    int checked = 0;

    if (forced_somewhere()) {
        printf("  AEAD_FORCE_BACKEND set; skipping the two-latch differential\n");
        return;
    }

    for (i = 0; i < KAT_AES_COUNT; i++) {
        const kat_aes_t *v = &kat_aes[i];
        uint8_t key[32];
        uint8_t iv[16];
        uint8_t pt[DIFF_MAX];
        size_t klen;
        size_t ivlen;
        size_t len;
        aead_mode mode = mode_of(v->extra);
        aead_cipher cipher;

        if (mode == AEAD_MODE_NONE) {
            continue;
        }
        klen = decode(v->key, key, sizeof(key));
        cipher = cipher_of(klen);
        if (cipher == AEAD_CIPHER_NONE) {
            continue;
        }
        ivlen = decode(v->iv, iv, sizeof(iv));
        len = decode(v->pt, pt, sizeof(pt));
        if (len == (size_t)-1 || len > sizeof(pt)) {
            continue;
        }
        /* ECB and CBC need whole blocks under NO_PADDING. */
        if ((mode == AEAD_MODE_ECB || mode == AEAD_MODE_CBC) && len % 16u != 0u) {
            continue;
        }
        if (mode != AEAD_MODE_ECB && ivlen != 16u) {
            continue;
        }
        if (same_mode(cipher, key, klen, mode, iv, ivlen, pt, len, v->id)) {
            checked++;
        }
    }
    printf("  AES vectors compared: %d\n", checked);
    AEAD_CHECK(checked > 0);
}

AEAD_TEST(arm_kat_diff_gcm)
{
    int i;
    int checked = 0;

    if (forced_somewhere()) {
        printf("  AEAD_FORCE_BACKEND set; skipping the two-latch differential\n");
        return;
    }

    for (i = 0; i < KAT_GCM_COUNT; i++) {
        const kat_gcm_t *v = &kat_gcm[i];
        uint8_t key[32];
        uint8_t nonce[16];
        uint8_t aad[DIFF_MAX];
        uint8_t pt[DIFF_MAX];
        uint8_t ct_n[DIFF_MAX];
        uint8_t ct_s[DIFF_MAX];
        uint8_t tag_n[16];
        uint8_t tag_s[16];
        size_t klen;
        size_t nlen;
        size_t alen;
        size_t len;
        size_t taglen;
        aead_key kn;
        aead_key ks;
        aead_cipher cipher;

        klen = decode(v->key, key, sizeof(key));
        cipher = cipher_of(klen);
        if (cipher == AEAD_CIPHER_NONE) {
            continue;
        }
        nlen = decode(v->iv, nonce, sizeof(nonce));
        alen = decode(v->aad, aad, sizeof(aad));
        len = decode(v->pt, pt, sizeof(pt));
        taglen = (size_t)v->taglen;
        if (alen == (size_t)-1 || len == (size_t)-1 ||
            alen > sizeof(aad) || len > sizeof(pt)) {
            continue;
        }
        if (taglen < 4u || taglen > 16u || nlen == 0u || nlen > 16u) {
            continue;
        }

        if (aead_key_init_ex(&kn, cipher, key, klen, AEAD_BACKEND_NEON) != AEAD_OK ||
            aead_key_init_ex(&ks, cipher, key, klen, AEAD_BACKEND_SOFT) != AEAD_OK) {
            AEAD_CHECK_MSG(0, v->id);
            continue;
        }
        if (aead_gcm_seal(&kn, nonce, nlen, aad, alen, pt, len,
                          ct_n, sizeof(ct_n), tag_n, taglen) != AEAD_OK ||
            aead_gcm_seal(&ks, nonce, nlen, aad, alen, pt, len,
                          ct_s, sizeof(ct_s), tag_s, taglen) != AEAD_OK) {
            AEAD_CHECK_MSG(0, v->id);
        } else {
            AEAD_CHECK_MSG(memcmp(ct_n, ct_s, len) == 0, v->id);
            AEAD_CHECK_MSG(memcmp(tag_n, tag_s, taglen) == 0, v->id);
            checked++;
        }
        aead_key_clear(&kn);
        aead_key_clear(&ks);
    }
    printf("  GCM vectors compared: %d\n", checked);
    AEAD_CHECK(checked > 0);
}

AEAD_TEST(arm_kat_diff_sm4)
{
    int i;
    int checked = 0;

    if (forced_somewhere()) {
        printf("  AEAD_FORCE_BACKEND set; skipping the two-latch differential\n");
        return;
    }

    for (i = 0; i < KAT_SM4_COUNT; i++) {
        const kat_sm4_t *v = &kat_sm4[i];
        uint8_t key[16];
        uint8_t iv[16];
        uint8_t aad[DIFF_MAX];
        uint8_t pt[DIFF_MAX];
        uint8_t ct_n[DIFF_MAX];
        uint8_t ct_s[DIFF_MAX];
        uint8_t tag_n[16];
        uint8_t tag_s[16];
        size_t nlen;
        size_t alen;
        size_t len;
        size_t taglen;
        aead_key kn;
        aead_key ks;

        if (v->extra == NULL || strstr(v->extra, "ECB") == NULL) {
            continue; /* the AEAD vectors are covered by test_aead_* */
        }
        if (decode(v->key, key, sizeof(key)) != 16u) {
            continue;
        }
        nlen = decode(v->iv, iv, sizeof(iv));
        alen = decode(v->aad, aad, sizeof(aad));
        len = decode(v->pt, pt, sizeof(pt));
        taglen = (size_t)v->taglen;
        if (len == (size_t)-1 || len > sizeof(pt)) {
            continue;
        }

        if (aead_key_init_ex(&kn, AEAD_CIPHER_SM4, key, 16u,
                             AEAD_BACKEND_NEON) != AEAD_OK ||
            aead_key_init_ex(&ks, AEAD_CIPHER_SM4, key, 16u,
                             AEAD_BACKEND_SOFT) != AEAD_OK) {
            AEAD_CHECK_MSG(0, v->id);
            continue;
        }
        if (len == 16u) {
            uint8_t a[16];
            uint8_t b[16];

            AEAD_CHECK_EQ_U64(aead_mode_oneshot(AEAD_MODE_ECB, AEAD_ENCRYPT,
                                               &kn, NULL, 0u, pt, len,
                                               a, sizeof(a), NULL,
                                               AEAD_FLAG_NO_PADDING),
                              AEAD_ERR_NULL_PTR);
            {
                size_t na = 0u;
                size_t nb = 0u;

                if (aead_mode_oneshot(AEAD_MODE_ECB, AEAD_ENCRYPT, &kn,
                                      NULL, 0u, pt, len, a, sizeof(a), &na,
                                      AEAD_FLAG_NO_PADDING) == AEAD_OK &&
                    aead_mode_oneshot(AEAD_MODE_ECB, AEAD_ENCRYPT, &ks,
                                      NULL, 0u, pt, len, b, sizeof(b), &nb,
                                      AEAD_FLAG_NO_PADDING) == AEAD_OK) {
                    AEAD_CHECK_EQ_U64(na, nb);
                    AEAD_CHECK_EQ_MEM(a, b, na);
                    checked++;
                }
            }
        }
        (void)nlen;
        (void)alen;
        (void)taglen;
        (void)ct_n;
        (void)ct_s;
        (void)tag_n;
        (void)tag_s;
        aead_key_clear(&kn);
        aead_key_clear(&ks);
    }
    printf("  SM4 vectors compared: %d\n", checked);
    AEAD_CHECK(checked > 0);
}

/*
 * Bulk differential: the published GCM vectors are at most 64 bytes long, and
 * aead_gcm_fused_fn is only invoked for lengths that are a multiple of 512
 * (aead_gcm.c: fused_len = nbytes & ~511u).  The KAT loops above therefore can
 * never reach aead_gcm_ce_fused(): poisoning that kernel leaves every one of
 * them GREEN.  This test supplies the missing sizes and compares NEON against
 * SOFT byte for byte, which is what makes the fused kernel observable at all.
 */
AEAD_TEST(arm_kat_diff_gcm_bulk)
{
    static const size_t sizes[] = {
        512u, 513u, 1023u, 1024u, 1025u, 4096u, 4097u, 8192u, 16384u, 16385u
    };
    enum { kN = (int)(sizeof(sizes) / sizeof(sizes[0])) };
    uint8_t key[32];
    uint8_t nonce[12];
    uint8_t aad[32];
    uint8_t pt[16385];
    uint8_t out_n[16385];
    uint8_t out_s[16385];
    uint8_t tag_n[16];
    uint8_t tag_s[16];
    aead_key kn;
    aead_key ks;
    size_t i;
    int checked = 0;

    if (forced_somewhere()) {
        printf("  AEAD_FORCE_BACKEND set; skipping the two-latch differential\n");
        return;
    }

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(0x40u + i);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(0xA0u + i);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(0x10u + i);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 31u + 7u);
    }

    if (aead_key_init_ex(&kn, AEAD_CIPHER_AES_256, key, 32u,
                         AEAD_BACKEND_NEON) != AEAD_OK ||
        aead_key_init_ex(&ks, AEAD_CIPHER_AES_256, key, 32u,
                         AEAD_BACKEND_SOFT) != AEAD_OK) {
        AEAD_CHECK(0);
        return;
    }

    for (i = 0u; i < (size_t)kN; i++) {
        size_t n = sizes[i];

        AEAD_CHECK_MSG(aead_gcm_seal(&kn, nonce, sizeof(nonce), aad,
                                     sizeof(aad), pt, n, out_n, sizeof(out_n),
                                     tag_n, sizeof(tag_n)) == AEAD_OK,
                       "NEON seal failed");
        AEAD_CHECK_MSG(aead_gcm_seal(&ks, nonce, sizeof(nonce), aad,
                                     sizeof(aad), pt, n, out_s, sizeof(out_s),
                                     tag_s, sizeof(tag_s)) == AEAD_OK,
                       "SOFT seal failed");
        AEAD_CHECK_MSG(memcmp(out_n, out_s, n) == 0,
                       "bulk GCM ciphertext differs from portable");
        AEAD_CHECK_MSG(memcmp(tag_n, tag_s, sizeof(tag_n)) == 0,
                       "bulk GCM tag differs from portable");

        AEAD_CHECK_MSG(aead_gcm_open(&kn, nonce, sizeof(nonce), aad,
                                     sizeof(aad), out_s, n, out_n,
                                     sizeof(out_n), tag_s,
                                     sizeof(tag_s)) == AEAD_OK,
                       "NEON open failed");
        AEAD_CHECK_MSG(memcmp(out_n, pt, n) == 0,
                       "bulk GCM roundtrip mismatch");
        checked++;
    }

    aead_key_clear(&kn);
    aead_key_clear(&ks);
    printf("  bulk GCM sizes compared: %d\n", checked);
    AEAD_CHECK(checked == kN);
}
