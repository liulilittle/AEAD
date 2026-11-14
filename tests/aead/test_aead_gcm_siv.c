/*
 * test_aead_gcm_siv.c -- AES-GCM-SIV (RFC 8452) correctness.
 *
 * Coverage:
 *   - all 44 vectors in tests/vectors/kat_gcmsiv.h (AES-128 and AES-256),
 *   - the RFC 8452 section 8 worked example, reproduced step by step: its
 *     length block is 0x38 for a 7-byte AAD, i.e. a little-endian BIT count.
 *     The test recomputes the message-authentication key, the message-
 *     encryption key, POLYVAL, the pre-encryption S_s and the tag from the
 *     RFC's printed intermediates, so a byte-count or big-endian length block
 *     fails at the first differing step,
 *   - determinism and nonce sensitivity,
 *   - negative: tampered tag/AAD/ciphertext/nonce, wrong nonce and tag lengths,
 *     AES-192 (no GCM-SIV definition), out_cap, overlap, verify-only.
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_modes_internal.h"
#include "test_key_fixture.h"

#include "vectors/kat_gcmsiv.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define MAXB 512u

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

AEAD_TEST(aead_gcm_siv_kat)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_GCMSIV_COUNT; i++) {
        const kat_gcmsiv_t *v = &kat_gcmsiv[i];
        uint8_t key[64];
        uint8_t kgk2[64];
        uint8_t nonce[16];
        uint8_t aad[MAXB];
        uint8_t pt[MAXB];
        uint8_t want_ct[MAXB];
        uint8_t want_tag[16];
        uint8_t ct[MAXB];
        uint8_t tag[16];
        uint8_t back[MAXB];
        aead_siv_key k;
        size_t klen;
        size_t nlen;
        size_t alen;
        size_t plen;
        size_t tlen;
        aead_cipher cipher;
        aead_status st;

        klen = dec(v->key, key, sizeof(key));
        nlen = dec(v->iv, nonce, sizeof(nonce));
        alen = dec(v->aad, aad, sizeof(aad));
        plen = dec(v->pt, pt, sizeof(pt));
        AEAD_CHECK(dec(v->ct, want_ct, sizeof(want_ct)) == plen);
        tlen = dec(v->tag, want_tag, sizeof(want_tag));
        AEAD_CHECK(nlen == 12u && tlen == 16u);

        /*
         * RFC 8452's "key-generating key" is the KAT's `key` (16 or 32 bytes).
         * The public aead_siv_key always carries two schedules, and
         * aead_aead.h says "For AES-GCM-SIV pass cipher = AES_128 and
         * key_len = 32", i.e. the first half is the KGK.  Duplicate it so the
         * fixture accepts the length; GCM-SIV only ever reads schedule 1.
         */
        memcpy(kgk2, key, klen);
        memcpy(kgk2 + klen, key, klen);
        cipher = (klen == 16u) ? AEAD_CIPHER_AES_128 : AEAD_CIPHER_AES_256;
        AEAD_CHECK(aead_test_siv_key_set(&k, cipher, kgk2, 2u * klen)
                   == AEAD_OK);

        memset(ct, 0, sizeof(ct));
        memset(tag, 0, sizeof(tag));
        st = aead_gcm_siv_seal(&k, nonce, nlen, alen ? aad : NULL, alen,
                               plen ? pt : NULL, plen, ct, sizeof(ct), tag,
                               tlen);
        AEAD_CHECK_MSG(st == AEAD_OK, v->id);
        AEAD_CHECK_EQ_MEM(ct, want_ct, plen);
        AEAD_CHECK_EQ_MEM(tag, want_tag, tlen);

        st = aead_gcm_siv_open(&k, nonce, nlen, alen ? aad : NULL, alen,
                               plen ? ct : NULL, plen, back, sizeof(back),
                               want_tag, tlen);
        AEAD_CHECK_MSG(st == AEAD_OK, v->id);
        AEAD_CHECK_EQ_MEM(back, pt, plen);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, KAT_GCMSIV_COUNT);
}

/* ------------------------------------------------------------------ */
/* RFC 8452 section 8 worked example, step by step                     */
/* ------------------------------------------------------------------ */

/*
 * Every intermediate below is copied from the RFC text, so this test fails at
 * the exact step that is wrong rather than only at the tag.
 *
 * The length block 38000000000000005800000000000000 is the decisive value:
 * 7 bytes -> 0x38 = 56 bits, 11 bytes -> 0x58 = 88 bits, both little-endian.
 * A byte-count encoding would read 0700... and 0b00..., and a big-endian
 * encoding would read 0000...0038.
 */
AEAD_TEST(aead_gcm_siv_rfc8452_worked_example)
{
    static const char *kgk_hex = "ee8e1ed9ff2540ae8f2ba9f50bc2f27c";
    static const char *nonce_hex = "752abad3e0afb5f434dc4310";
    static const char *aad_hex = "6578616d706c65";            /* "example" */
    static const char *pt_hex = "48656c6c6f20776f726c64";    /* "Hello world" */
    static const char *auth_key_hex = "310728d9911f1f3837b24316c3fab9a0";
    static const char *enc_key_hex = "a4c5ae6249963279c100be4d7e2c6edd";
    static const char *polyval_hex = "ad7fcf0b5169851662672f3c5f95138f";
    static const char *s_pre_hex = "d85575d8b1c630e256bb6c2c5f95130f";
    static const char *tag_hex = "4fbcdeb7e4793f4a1d7e4faa70100af1";
    static const char *keystream_hex = "1551f2c1787e81deac9a99f139540ab5";
    static const char *result_hex = "5d349ead175ef6b1def6fd";

    uint8_t kgk[16];
    uint8_t nonce[12];
    uint8_t aad[16];
    uint8_t pt[32];
    uint8_t auth_key[16];
    uint8_t enc_key[16];
    uint8_t acc[16];
    uint8_t rk[AEAD_AES_RK_BYTES];
    unsigned rounds = 0u;
    uint8_t blk[16];
    uint8_t out[16];
    uint8_t material[32];
    uint8_t lenblk[16];
    uint8_t ctr[16];
    uint8_t ks[16];
    uint8_t want[16];
    size_t alen;
    size_t plen;
    size_t produced = 0u;
    uint32_t i = 0u;
    unsigned j;

    AEAD_CHECK(dec(kgk_hex, kgk, sizeof(kgk)) == 16u);
    AEAD_CHECK(dec(nonce_hex, nonce, sizeof(nonce)) == 12u);
    alen = dec(aad_hex, aad, sizeof(aad));
    plen = dec(pt_hex, pt, sizeof(pt));
    AEAD_CHECK(alen == 7u && plen == 11u);

    /* Step 1: derive the two per-message keys. */
    aead_aes_expand_key(rk, kgk, 16u, &rounds);
    while (produced < 32u) {
        aead_store_le32(blk, i);
        memcpy(blk + 4, nonce, 12u);
        aead_aes_encrypt_block_soft(out, blk, rk, rounds);
        memcpy(material + produced, out, 8u);
        produced += 8u;
        i++;
    }
    AEAD_CHECK(dec(auth_key_hex, want, sizeof(want)) == 16u);
    AEAD_CHECK_EQ_MEM(material, want, 16u);
    AEAD_CHECK(dec(enc_key_hex, want, sizeof(want)) == 16u);
    AEAD_CHECK_EQ_MEM(material + 16, want, 16u);
    memcpy(auth_key, material, 16u);
    memcpy(enc_key, material + 16, 16u);

    /* Step 2: POLYVAL over padded AAD, padded PT and the length block. */
    memset(acc, 0, 16u);
    {
        uint8_t padded[16];

        memset(padded, 0, 16u);
        memcpy(padded, aad, alen);
        aead_xor16(acc, padded);
        aead_polyval_mul_soft(acc, auth_key);

        memset(padded, 0, 16u);
        memcpy(padded, pt, plen);
        aead_xor16(acc, padded);
        aead_polyval_mul_soft(acc, auth_key);
    }
    /* 0x38 = 56 bits, 0x58 = 88 bits, both little-endian. */
    AEAD_CHECK(alen * 8u == 0x38u && plen * 8u == 0x58u);
    aead_store_le64(lenblk, (uint64_t)alen * 8u);
    aead_store_le64(lenblk + 8, (uint64_t)plen * 8u);
    {
        static const uint8_t want_lenblk[16] = {
            0x38, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
            0x58, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
        };

        AEAD_CHECK_EQ_MEM(lenblk, want_lenblk, 16u);
    }
    aead_xor16(acc, lenblk);
    aead_polyval_mul_soft(acc, auth_key);

    AEAD_CHECK(dec(polyval_hex, want, sizeof(want)) == 16u);
    AEAD_CHECK_EQ_MEM(acc, want, 16u);

    /* Step 3: xor the nonce, clear the top bit, encrypt. */
    for (j = 0u; j < 12u; j++) {
        acc[j] = (uint8_t)(acc[j] ^ nonce[j]);
    }
    acc[15] = (uint8_t)(acc[15] & 0x7fu);
    AEAD_CHECK(dec(s_pre_hex, want, sizeof(want)) == 16u);
    AEAD_CHECK_EQ_MEM(acc, want, 16u);

    {
        uint8_t erk[AEAD_AES_RK_BYTES];
        unsigned er = 0u;

        aead_aes_expand_key(erk, enc_key, 16u, &er);
        aead_aes_encrypt_block_soft(out, acc, erk, er);
        AEAD_CHECK(dec(tag_hex, want, sizeof(want)) == 16u);
        AEAD_CHECK_EQ_MEM(out, want, 16u);

        /* Step 4: the first keystream block. */
        memcpy(ctr, out, 16u);
        ctr[15] = (uint8_t)(ctr[15] | 0x80u);
        aead_aes_encrypt_block_soft(ks, ctr, erk, er);
        AEAD_CHECK(dec(keystream_hex, want, sizeof(want)) == 16u);
        AEAD_CHECK_EQ_MEM(ks, want, 16u);

        /* Step 5: the ciphertext. */
        {
            uint8_t got[32];
            size_t k;

            for (k = 0u; k < plen; k++) {
                got[k] = (uint8_t)(pt[k] ^ ks[k]);
            }
            AEAD_CHECK(dec(result_hex, want, sizeof(want)) == 11u);
            AEAD_CHECK_EQ_MEM(got, want, plen);
        }
    }

    /* Finally, the library must reproduce the whole thing. */
    {
        aead_siv_key k;
        uint8_t kgk2[32];
        uint8_t got_ct[32];
        uint8_t got_tag[16];

        memcpy(kgk2, kgk, 16u);
        memcpy(kgk2 + 16, kgk, 16u);
        AEAD_CHECK(aead_test_siv_key_set(&k, AEAD_CIPHER_AES_128, kgk2, 32u)
                   == AEAD_OK);
        AEAD_CHECK(aead_gcm_siv_seal(&k, nonce, 12u, aad, alen, pt, plen,
                                     got_ct, sizeof(got_ct), got_tag, 16u)
                   == AEAD_OK);
        AEAD_CHECK(dec(result_hex, want, sizeof(want)) == 11u);
        AEAD_CHECK_EQ_MEM(got_ct, want, plen);
        AEAD_CHECK(dec(tag_hex, want, sizeof(want)) == 16u);
        AEAD_CHECK_EQ_MEM(got_tag, want, 16u);
    }
}

/* Determinism and nonce sensitivity. */
AEAD_TEST(aead_gcm_siv_deterministic)
{
    uint8_t key[32];
    uint8_t kgk2[32];
    uint8_t nonce[12];
    uint8_t aad[16];
    uint8_t pt[40];
    uint8_t c1[40];
    uint8_t c2[40];
    uint8_t t1[16];
    uint8_t t2[16];
    aead_siv_key k;
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 5u + 2u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i + 0x44u);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i + 0x66u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 9u);
    }
    memcpy(kgk2, key, 16u);
    memcpy(kgk2 + 16, key, 16u);
    AEAD_CHECK(aead_test_siv_key_set(&k, AEAD_CIPHER_AES_128, kgk2, 32u)
               == AEAD_OK);

    AEAD_CHECK(aead_gcm_siv_seal(&k, nonce, 12u, aad, sizeof(aad), pt,
                                 sizeof(pt), c1, sizeof(c1), t1, 16u)
               == AEAD_OK);
    AEAD_CHECK(aead_gcm_siv_seal(&k, nonce, 12u, aad, sizeof(aad), pt,
                                 sizeof(pt), c2, sizeof(c2), t2, 16u)
               == AEAD_OK);
    AEAD_CHECK_EQ_MEM(c1, c2, sizeof(c1));
    AEAD_CHECK_EQ_MEM(t1, t2, 16u);

    nonce[11] ^= 0x80u;
    AEAD_CHECK(aead_gcm_siv_seal(&k, nonce, 12u, aad, sizeof(aad), pt,
                                 sizeof(pt), c2, sizeof(c2), t2, 16u)
               == AEAD_OK);
    AEAD_CHECK(memcmp(t1, t2, 16u) != 0);
    AEAD_CHECK(memcmp(c1, c2, sizeof(c1)) != 0);
}

/* ------------------------------------------------------------------ */
/* Negative                                                            */
/* ------------------------------------------------------------------ */

AEAD_TEST(aead_gcm_siv_negative)
{
    uint8_t key[16];
    uint8_t kgk2[32];
    uint8_t nonce[12];
    uint8_t aad[20];
    uint8_t pt[48];
    uint8_t ct[48];
    uint8_t tag[16];
    uint8_t bad[16];
    uint8_t back[48];
    aead_siv_key k;
    unsigned i;
    aead_status st;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 3u + 5u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i + 0x30u);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i + 0x60u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 7u);
    }
    memcpy(kgk2, key, 16u);
    memcpy(kgk2 + 16, key, 16u);
    AEAD_CHECK(aead_test_siv_key_set(&k, AEAD_CIPHER_AES_128, kgk2, 32u)
               == AEAD_OK);

    st = aead_gcm_siv_seal(&k, nonce, 12u, aad, sizeof(aad), pt, sizeof(pt),
                           ct, sizeof(ct), tag, 16u);
    AEAD_CHECK(st == AEAD_OK);

    memcpy(bad, tag, 16u);
    bad[9] ^= 0x04u;
    memset(back, 0xEE, sizeof(back));
    st = aead_gcm_siv_open(&k, nonce, 12u, aad, sizeof(aad), ct, sizeof(ct),
                           back, sizeof(back), bad, 16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    for (i = 0u; i < sizeof(back); i++) {
        AEAD_CHECK(back[i] == 0u);
    }

    {
        uint8_t bad_aad[20];

        memcpy(bad_aad, aad, sizeof(aad));
        bad_aad[1] ^= 0x02u;
        st = aead_gcm_siv_open(&k, nonce, 12u, bad_aad, sizeof(bad_aad), ct,
                               sizeof(ct), back, sizeof(back), tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    }
    {
        uint8_t bad_ct[48];

        memcpy(bad_ct, ct, sizeof(ct));
        bad_ct[0] ^= 0x01u;
        st = aead_gcm_siv_open(&k, nonce, 12u, aad, sizeof(aad), bad_ct,
                               sizeof(bad_ct), back, sizeof(back), tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    }
    {
        uint8_t bad_nonce[12];

        memcpy(bad_nonce, nonce, sizeof(nonce));
        bad_nonce[0] ^= 0x01u;
        st = aead_gcm_siv_open(&k, bad_nonce, 12u, aad, sizeof(aad), ct,
                               sizeof(ct), back, sizeof(back), tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    }

    /* nonce must be exactly 12 bytes; tag exactly 16. */
    AEAD_CHECK_EQ_U64(aead_gcm_siv_seal(&k, nonce, 8u, NULL, 0u, pt, 1u, back,
                                        sizeof(back), tag, 16u),
                      AEAD_ERR_NONCE_LEN);
    AEAD_CHECK_EQ_U64(aead_gcm_siv_seal(&k, nonce, 16u, NULL, 0u, pt, 1u, back,
                                        sizeof(back), tag, 16u),
                      AEAD_ERR_NONCE_LEN);
    AEAD_CHECK_EQ_U64(aead_gcm_siv_seal(&k, nonce, 12u, NULL, 0u, pt, 1u, back,
                                        sizeof(back), tag, 15u),
                      AEAD_ERR_TAG_LEN);

    /* out_cap, nothing written. */
    memset(back, 0x77, sizeof(back));
    st = aead_gcm_siv_seal(&k, nonce, 12u, aad, sizeof(aad), pt, sizeof(pt),
                           back, sizeof(pt) - 1u, tag, 16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_BUFFER_TOO_SMALL);
    for (i = 0u; i < sizeof(back); i++) {
        AEAD_CHECK(back[i] == 0x77u);
    }

    /* Overlap. */
    {
        uint8_t buf[128];

        memcpy(buf, pt, sizeof(pt));
        st = aead_gcm_siv_seal(&k, nonce, 12u, NULL, 0u, buf, 32u, buf + 4,
                               64u, tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_OVERLAP);
    }

    /* In-place. */
    {
        uint8_t buf[48];
        uint8_t tag2[16];

        memcpy(buf, pt, sizeof(pt));
        st = aead_gcm_siv_seal(&k, nonce, 12u, aad, sizeof(aad), buf,
                               sizeof(buf), buf, sizeof(buf), tag2, 16u);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(buf, ct, sizeof(ct));
        AEAD_CHECK_EQ_MEM(tag2, tag, 16u);
        st = aead_gcm_siv_open(&k, nonce, 12u, aad, sizeof(aad), buf,
                               sizeof(buf), buf, sizeof(buf), tag2, 16u);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(buf, pt, sizeof(pt));
    }

    /* Verify-only. */
    st = aead_gcm_siv_open(&k, nonce, 12u, aad, sizeof(aad), ct, sizeof(ct),
                           NULL, 0u, tag, 16u);
    AEAD_CHECK(st == AEAD_OK);
    st = aead_gcm_siv_open(&k, nonce, 12u, aad, sizeof(aad), ct, sizeof(ct),
                           NULL, 0u, bad, 16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);

    /* AES-192 has no GCM-SIV definition. */
    {
        aead_siv_key k192;
        uint8_t k48[48];

        memset(k48, 0x5A, sizeof(k48));
        AEAD_CHECK(aead_test_siv_key_set(&k192, AEAD_CIPHER_AES_192, k48, 48u)
                   == AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_gcm_siv_seal(&k192, nonce, 12u, NULL, 0u, pt, 1u,
                                            back, sizeof(back), tag, 16u),
                          AEAD_ERR_NOT_SUPPORTED);
    }
}
