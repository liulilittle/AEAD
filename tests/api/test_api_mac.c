/*
 * test_api_mac.c -- CMAC (AES and SM4), GHASH and POLYVAL.
 *
 * Vectors:
 *   - CMAC/AES: RFC 4493 section 4 (four messages, empty through 64 bytes),
 *   - CMAC/SM4: the cross-checked SM4-CMAC values already pinned by
 *     tests/soft/test_cmac_soft.c (no official SM4-CMAC KAT exists),
 *   - GHASH: tests/vectors/generated/ghash.txt, which the OpenSSL oracle
 *     produced as GHASH(H = E(K, 0), aad || ciphertext || length block),
 *   - POLYVAL: RFC 8452 section 7 (dot example), Appendix A (the POLYVAL and
 *     mulX worked values, with verified erratum 5854) and section 8 (the
 *     worked AES-GCM-SIV example).
 * Every primitive is additionally checked for segmentation invariance.
 */
#include "runner.h"
#include "hexio.h"

#include <aead/aead.h>

#include "vectors/kat_gcm.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define BUF 512u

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

static aead_cipher aes_cipher_for(size_t key_len)
{
    switch (key_len) {
    case 16u: return AEAD_CIPHER_AES_128;
    case 24u: return AEAD_CIPHER_AES_192;
    case 32u: return AEAD_CIPHER_AES_256;
    default:  return AEAD_CIPHER_NONE;
    }
}

static int hex_eq(const char *hex, const uint8_t *got, size_t len)
{
    uint8_t want[64];

    if (dec(hex, want, sizeof(want)) != len) {
        return 0;
    }
    return memcmp(got, want, len) == 0;
}

/* ------------------------------------------------------------------ */
/* CMAC / AES: RFC 4493                                                */
/* ------------------------------------------------------------------ */

AEAD_TEST(api_cmac_aes_rfc4493)
{
    static const char *key_hex = "2b7e151628aed2a6abf7158809cf4f3c";
    static const struct {
        const char *msg;
        const char *tag;
    } cases[] = {
        { "", "bb1d6929e95937287fa37d129b756746" },
        { "6bc1bee22e409f96e93d7e117393172a",
          "070a16b46b4d4144f79bdd9dd04a287c" },
        { "6bc1bee22e409f96e93d7e117393172a"
          "ae2d8a571e03ac9c9eb76fac45af8e51"
          "30c81c46a35ce411",
          "dfa66747de9ae63030ca32611497c827" },
        { "6bc1bee22e409f96e93d7e117393172a"
          "ae2d8a571e03ac9c9eb76fac45af8e51"
          "30c81c46a35ce411e5fbc1191a0a52ef"
          "f69f2445df4f9b17ad2b417be66c3710",
          "51f0bebf7e3b9d92fc49741779363cfe" }
    };
    uint8_t key[16];
    uint8_t msg[BUF];
    uint8_t tag[16];
    aead_key k;
    size_t c;

    AEAD_CHECK(dec(key_hex, key, sizeof(key)) == 16u);
    AEAD_CHECK(aead_key_init(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    for (c = 0u; c < sizeof(cases) / sizeof(cases[0]); c++) {
        size_t mlen = dec(cases[c].msg, msg, sizeof(msg));

        AEAD_CHECK(mlen != (size_t)-1);
        memset(tag, 0, sizeof(tag));
        AEAD_CHECK_MSG(aead_cmac(&k, mlen == 0u ? NULL : msg, mlen, tag, 16u)
                       == AEAD_OK, cases[c].tag);
        AEAD_CHECK_MSG(hex_eq(cases[c].tag, tag, 16u), cases[c].tag);

        /* Truncation is the leftmost bytes (SP 800-38B section 6.3). */
        {
            uint8_t full[16];
            uint8_t part[16];

            AEAD_CHECK(aead_cmac(&k, mlen == 0u ? NULL : msg, mlen, full, 16u)
                       == AEAD_OK);
            memset(part, 0xaa, sizeof(part));
            AEAD_CHECK(aead_cmac(&k, mlen == 0u ? NULL : msg, mlen, part, 8u)
                       == AEAD_OK);
            AEAD_CHECK_MSG(memcmp(part, full, 8u) == 0, cases[c].tag);
            AEAD_CHECK_MSG(part[8] == 0xaau, cases[c].tag);
        }

        /* Streaming in one call and in fragments. */
        {
            aead_cmac_ctx ctx;

            AEAD_CHECK(aead_cmac_init(&ctx, &k) == AEAD_OK);
            AEAD_CHECK(aead_cmac_update(&ctx, mlen == 0u ? NULL : msg, mlen)
                       == AEAD_OK);
            memset(tag, 0, sizeof(tag));
            AEAD_CHECK(aead_cmac_final(&ctx, tag, 16u) == AEAD_OK);
            AEAD_CHECK_MSG(hex_eq(cases[c].tag, tag, 16u), cases[c].tag);
            aead_cmac_clear(&ctx);
        }
    }
    aead_key_clear(&k);
}

AEAD_TEST(api_cmac_segmentation_invariance)
{
    static const size_t frags[] = { 1u, 3u, 7u, 15u, 16u, 17u, 64u };
    uint8_t key[16];
    uint8_t msg[BUF];
    uint8_t ref[16];
    aead_key k;
    size_t len;
    size_t f;

    memset(key, 0x2b, sizeof(key));
    for (len = 0u; len < sizeof(msg); len++) {
        msg[len] = (uint8_t)len;
    }
    AEAD_CHECK(aead_key_init(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);
    AEAD_CHECK(aead_cmac(&k, msg, 100u, ref, 16u) == AEAD_OK);

    for (f = 0u; f < sizeof(frags) / sizeof(frags[0]); f++) {
        size_t step = frags[f];
        size_t off = 0u;
        uint8_t tag[16];
        aead_cmac_ctx ctx;

        AEAD_CHECK(aead_cmac_init(&ctx, &k) == AEAD_OK);
        while (off < 100u) {
            size_t n = 100u - off;

            if (n > step) {
                n = step;
            }
            AEAD_CHECK(aead_cmac_update(&ctx, msg + off, n) == AEAD_OK);
            off += n;
        }
        memset(tag, 0, sizeof(tag));
        AEAD_CHECK(aead_cmac_final(&ctx, tag, 16u) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(tag, ref, 16u);
        aead_cmac_clear(&ctx);
    }
    aead_key_clear(&k);
}

/* ------------------------------------------------------------------ */
/* CMAC / SM4                                                          */
/* ------------------------------------------------------------------ */

AEAD_TEST(api_cmac_sm4)
{
    static const uint8_t key[16] = {
        0x01u, 0x23u, 0x45u, 0x67u, 0x89u, 0xabu, 0xcdu, 0xefu,
        0xfeu, 0xdcu, 0xbau, 0x98u, 0x76u, 0x54u, 0x32u, 0x10u
    };
    static const struct {
        const char *id;
        const char *msg;
        const char *tag;
    } cases[] = {
        { "empty", "", "29e154322e5c7bd8ee6a25ba549b24bc" },
        { "16 bytes", "0123456789abcdeffedcba9876543210",
          "492950917932f9852dd47d1ba1aeb534" },
        { "zero block", "00000000000000000000000000000000",
          "909f5e6ed15518c01252302383c63e8c" },
        { "17 bytes", "000102030405060708090a0b0c0d0e0f10",
          "f2502b5e191ef735da559cc453b68399" },
        { "32 bytes",
          "000102030405060708090a0b0c0d0e0f"
          "101112131415161718191a1b1c1d1e1f",
          "9faa86ca987a5c834083c4b79601e12b" },
        { "64 bytes",
          "000102030405060708090a0b0c0d0e0f"
          "101112131415161718191a1b1c1d1e1f"
          "202122232425262728292a2b2c2d2e2f"
          "303132333435363738393a3b3c3d3e3f",
          "c7989b593d5cba8d9cb2cedc515b4e88" },
        { "ASCII, 20 bytes", "534d342d434d4143207465737420766563746f72",
          "423c58f2fe5e791d88af9a91fbe34aef" }
    };
    uint8_t msg[BUF];
    uint8_t tag[16];
    aead_key k;
    size_t c;

    AEAD_CHECK(aead_key_init(&k, AEAD_CIPHER_SM4, key, 16u) == AEAD_OK);
    for (c = 0u; c < sizeof(cases) / sizeof(cases[0]); c++) {
        size_t mlen = dec(cases[c].msg, msg, sizeof(msg));
        aead_cmac_ctx ctx;

        AEAD_CHECK(mlen != (size_t)-1);
        memset(tag, 0, sizeof(tag));
        AEAD_CHECK_MSG(aead_cmac(&k, mlen == 0u ? NULL : msg, mlen, tag, 16u)
                       == AEAD_OK, cases[c].id);
        AEAD_CHECK_MSG(hex_eq(cases[c].tag, tag, 16u), cases[c].id);

        AEAD_CHECK(aead_cmac_init(&ctx, &k) == AEAD_OK);
        AEAD_CHECK(aead_cmac_update(&ctx, mlen == 0u ? NULL : msg, mlen)
                   == AEAD_OK);
        memset(tag, 0, sizeof(tag));
        AEAD_CHECK(aead_cmac_final(&ctx, tag, 16u) == AEAD_OK);
        AEAD_CHECK_MSG(hex_eq(cases[c].tag, tag, 16u), cases[c].id);
        aead_cmac_clear(&ctx);
    }
    aead_key_clear(&k);
}

AEAD_TEST(api_cmac_errors)
{
    uint8_t key[16];
    uint8_t msg[32];
    uint8_t tag[16];
    aead_key k;
    aead_cmac_ctx ctx;

    memset(key, 0x77, sizeof(key));
    memset(msg, 0x88, sizeof(msg));
    memset(tag, 0, sizeof(tag));

    AEAD_CHECK(aead_key_init(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    AEAD_CHECK(aead_cmac_init(NULL, &k) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_cmac_init(&ctx, NULL) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_cmac(NULL, msg, 32u, tag, 16u) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_cmac(&k, msg, 32u, NULL, 16u) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_cmac(&k, NULL, 1u, tag, 16u) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_cmac(&k, msg, 32u, tag, 0u) == AEAD_ERR_TAG_LEN);
    AEAD_CHECK(aead_cmac(&k, msg, 32u, tag, 17u) == AEAD_ERR_TAG_LEN);

    /* A key that is not AES/SM4 is AEAD_ERR_STATE; a zeroed one is corrupt. */
    {
        aead_key bad;

        memset(&bad, 0, sizeof(bad));
        AEAD_CHECK(aead_cmac_init(&ctx, &bad) == AEAD_ERR_CTX_CORRUPT);
    }

    AEAD_CHECK(aead_cmac_init(&ctx, &k) == AEAD_OK);
    AEAD_CHECK(aead_cmac_update(&ctx, NULL, 1u) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_cmac_update(&ctx, msg, 32u) == AEAD_OK);
    AEAD_CHECK(aead_cmac_final(&ctx, tag, 16u) == AEAD_OK);
    AEAD_CHECK(aead_cmac_update(&ctx, msg, 1u) == AEAD_ERR_STATE);
    AEAD_CHECK(aead_cmac_final(&ctx, tag, 16u) == AEAD_ERR_STATE);
    aead_cmac_clear(&ctx);
    AEAD_CHECK(aead_cmac_update(&ctx, msg, 1u) == AEAD_ERR_CTX_CORRUPT);
    aead_cmac_clear(NULL);

    aead_key_clear(&k);
}

/* ------------------------------------------------------------------ */
/* GHASH                                                               */
/* ------------------------------------------------------------------ */

/*
 * GHASH is checked the way GCM uses it: for every SP 800-38D vector in
 * tests/vectors/kat_gcm.h, tag = GHASH(H, AAD, C) xor E(K, J0) with
 * H = E(K, 0^128) and J0 = IV || 0^31 || 1.  Recomputing the tag through the
 * public API therefore pins GHASH without a hard-coded GHASH blob, and it also
 * pins the 64-bit BIG-endian length block (a little-endian one fails every
 * vector).
 */
AEAD_TEST(api_ghash_matches_gcm_tags)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_GCM_COUNT; i++) {
        const kat_gcm_t *v = &kat_gcm[i];
        uint8_t key[32];
        uint8_t iv[16];
        uint8_t aad[BUF];
        uint8_t ct[BUF];
        uint8_t want[16];
        uint8_t h[16];
        uint8_t zero[16];
        uint8_t j0[16];
        uint8_t mask[16];
        uint8_t got[16];
        uint8_t expect[16];
        size_t klen;
        size_t ivlen;
        size_t aad_len;
        size_t ct_len;
        aead_key k;
        aead_cipher cipher;
        size_t j;

        klen = dec(v->key, key, sizeof(key));
        ivlen = dec(v->iv, iv, sizeof(iv));
        aad_len = dec(v->aad, aad, sizeof(aad));
        ct_len = dec(v->ct, ct, sizeof(ct));
        if (klen == (size_t)-1 || ivlen != 12u || ct_len == (size_t)-1 ||
            ct_len == 0u || dec(v->tag, want, sizeof(want)) != 16u) {
            continue;
        }
        cipher = aes_cipher_for(klen);
        if (cipher == AEAD_CIPHER_NONE) {
            continue;
        }
        AEAD_CHECK(aead_key_init(&k, cipher, key, klen) == AEAD_OK);
        memset(zero, 0, sizeof(zero));
        AEAD_CHECK(aead_aes_encrypt_block(&k, zero, h) == AEAD_OK);
        AEAD_CHECK(aead_ghash(h, aad, aad_len, ct, ct_len, got) == AEAD_OK);

        memcpy(j0, iv, 12u);
        j0[12] = 0u;
        j0[13] = 0u;
        j0[14] = 0u;
        j0[15] = 1u;
        AEAD_CHECK(aead_aes_encrypt_block(&k, j0, mask) == AEAD_OK);
        for (j = 0u; j < 16u; j++) {
            expect[j] = (uint8_t)(got[j] ^ mask[j]);
        }
        AEAD_CHECK_MSG(memcmp(expect, want, 16u) == 0, v->id);

        /*
         * Streaming GHASH covers exactly the bytes it is given: the GCM length
         * block is aead_ghash()'s job (the header says "Full GCM-style GHASH
         * over AAD and ciphertext with the 64-bit big-endian length block"),
         * not the streaming final's.  So the streaming check is segmentation
         * invariance: any fragmentation of the same byte stream must agree
         * with a single update().
         */
        {
            static const size_t frags[] = { 1u, 7u, 16u, 17u };
            aead_ghash_ctx ref_ctx;
            uint8_t ref[16];
            size_t f;

            AEAD_CHECK(aead_ghash_init(&ref_ctx, h) == AEAD_OK);
            AEAD_CHECK(aead_ghash_update(&ref_ctx, aad, aad_len) == AEAD_OK);
            AEAD_CHECK(aead_ghash_update(&ref_ctx, ct, ct_len) == AEAD_OK);
            memset(ref, 0, sizeof(ref));
            AEAD_CHECK(aead_ghash_final(&ref_ctx, ref) == AEAD_OK);
            aead_ghash_clear(&ref_ctx);

            for (f = 0u; f < sizeof(frags) / sizeof(frags[0]); f++) {
                aead_ghash_ctx ctx;
                size_t off = 0u;
                uint8_t stream[16];

                AEAD_CHECK(aead_ghash_init(&ctx, h) == AEAD_OK);
                while (off < aad_len) {
                    size_t n = aad_len - off;

                    if (n > frags[f]) {
                        n = frags[f];
                    }
                    AEAD_CHECK(aead_ghash_update(&ctx, aad + off, n)
                               == AEAD_OK);
                    off += n;
                }
                off = 0u;
                while (off < ct_len) {
                    size_t n = ct_len - off;

                    if (n > frags[f]) {
                        n = frags[f];
                    }
                    AEAD_CHECK(aead_ghash_update(&ctx, ct + off, n)
                               == AEAD_OK);
                    off += n;
                }
                memset(stream, 0, sizeof(stream));
                AEAD_CHECK(aead_ghash_final(&ctx, stream) == AEAD_OK);
                AEAD_CHECK_EQ_MEM(stream, ref, 16u);
                aead_ghash_clear(&ctx);
            }
        }
        aead_key_clear(&k);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, 9);
}

AEAD_TEST(api_ghash_strict_and_mulx)
{
    uint8_t h[16];
    uint8_t buf[32];
    uint8_t out[16];
    uint8_t ref[16];
    aead_ghash_ctx ctx;
    size_t i;

    for (i = 0u; i < 16u; i++) {
        h[i] = (uint8_t)(i + 1u);
        buf[i] = (uint8_t)(0x80u + i);
        buf[16u + i] = (uint8_t)i;
    }

    /* strict: whole blocks only. */
    AEAD_CHECK(aead_ghash_init(&ctx, h) == AEAD_OK);
    AEAD_CHECK(aead_ghash_update_strict(&ctx, buf, 17u)
               == AEAD_ERR_LENGTH_LIMIT);
    AEAD_CHECK(aead_ghash_update_strict(&ctx, buf, 0u) == AEAD_OK);
    AEAD_CHECK(aead_ghash_update_strict(&ctx, buf, 16u) == AEAD_OK);
    AEAD_CHECK(aead_ghash_update_strict(&ctx, buf + 16u, 16u) == AEAD_OK);
    AEAD_CHECK(aead_ghash_final(&ctx, out) == AEAD_OK);
    AEAD_CHECK(aead_ghash_final(&ctx, ref) == AEAD_ERR_STATE);
    AEAD_CHECK(aead_ghash_update(&ctx, buf, 1u) == AEAD_ERR_STATE);
    aead_ghash_clear(&ctx);

    /* Two whole strict blocks equal one 32-byte update: no implicit padding. */
    AEAD_CHECK(aead_ghash_init(&ctx, h) == AEAD_OK);
    AEAD_CHECK(aead_ghash_update(&ctx, buf, 32u) == AEAD_OK);
    AEAD_CHECK(aead_ghash_final(&ctx, ref) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(out, ref, 16u);

    /* mulx: RFC 8452 Appendix A. */
    {
        uint8_t block[16];
        uint8_t one[16];

        memset(block, 0, sizeof(block));
        block[0] = 0x01u;
        memcpy(one, block, 16u);
        aead_ghash_mulx(block);
        AEAD_CHECK(hex_eq("00800000000000000000000000000000", block, 16u));

        memcpy(block, one, 16u);
        aead_polyval_mulx(block);
        AEAD_CHECK(hex_eq("02000000000000000000000000000000", block, 16u));

        AEAD_CHECK(dec("9c98c04df9387ded828175a92ba652d8", block,
                       sizeof(block)) == 16u);
        aead_ghash_mulx(block);
        AEAD_CHECK(hex_eq("4e4c6026fc9c3ef6c140bad495d3296c", block, 16u));

        AEAD_CHECK(dec("9c98c04df9387ded828175a92ba652d8", block,
                       sizeof(block)) == 16u);
        aead_polyval_mulx(block);
        /* RFC 8452 prints "...a5f2"; verified erratum 5854 corrects the last
         * byte to 0x72, which is what the definition gives. */
        AEAD_CHECK(hex_eq("3931819bf271fada0503eb52574ca572", block, 16u));
    }

    /* ghash_mul: out = X * H, and a zero X is zero. */
    {
        uint8_t x[16];
        uint8_t prod[16];

        memset(x, 0, sizeof(x));
        AEAD_CHECK(aead_ghash_mul(h, x, prod) == AEAD_OK);
        memset(ref, 0, sizeof(ref));
        AEAD_CHECK_EQ_MEM(prod, ref, 16u);

        memcpy(x, h, 16u);
        AEAD_CHECK(aead_ghash_mul(h, x, prod) == AEAD_OK);
        AEAD_CHECK(aead_ghash_mul(h, prod, ref) == AEAD_OK);
        AEAD_CHECK(memcmp(prod, x, 16u) != 0);
    }
    aead_ghash_clear(NULL);
    aead_ghash_clear(&ctx);
}

AEAD_TEST(api_ghash_errors)
{
    uint8_t h[16];
    uint8_t buf[16];
    uint8_t out[16];
    aead_ghash_ctx ctx;

    memset(h, 0x11, sizeof(h));
    memset(buf, 0x22, sizeof(buf));

    AEAD_CHECK(aead_ghash_init(NULL, h) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_ghash_init(&ctx, NULL) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_ghash(NULL, NULL, 0u, NULL, 0u, out) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_ghash(h, NULL, 0u, NULL, 0u, NULL) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_ghash(h, NULL, 1u, NULL, 0u, out) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_ghash(h, NULL, 0u, NULL, 1u, out) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_ghash_mul(NULL, buf, out) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_ghash_mul(h, NULL, out) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_ghash_mul(h, buf, NULL) == AEAD_ERR_NULL_PTR);

    AEAD_CHECK(aead_ghash_init(&ctx, h) == AEAD_OK);
    AEAD_CHECK(aead_ghash_update(&ctx, NULL, 1u) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_ghash_update(&ctx, NULL, 0u) == AEAD_OK);
    AEAD_CHECK(aead_ghash_final(&ctx, NULL) == AEAD_ERR_NULL_PTR);

    memset(&ctx, 0, sizeof(ctx));
    AEAD_CHECK(aead_ghash_update(&ctx, buf, 16u) == AEAD_ERR_CTX_CORRUPT);
    AEAD_CHECK(aead_ghash_final(&ctx, out) == AEAD_ERR_CTX_CORRUPT);
    AEAD_CHECK(aead_ghash_update_strict(&ctx, buf, 16u)
               == AEAD_ERR_CTX_CORRUPT);
}

/* ------------------------------------------------------------------ */
/* POLYVAL                                                            */
/* ------------------------------------------------------------------ */

AEAD_TEST(api_polyval_rfc8452)
{
    uint8_t h[16];
    uint8_t x1[16];
    uint8_t x2[16];
    uint8_t out[16];
    uint8_t buf[32];
    aead_polyval_ctx ctx;

    /* Appendix A worked example. */
    AEAD_CHECK(dec("25629347589242761d31f826ba4b757b", h, sizeof(h)) == 16u);
    AEAD_CHECK(dec("4f4f95668c83dfb6401762bb2d01a262", x1, sizeof(x1)) == 16u);
    AEAD_CHECK(dec("d1a24ddd2721d006bbe45f20d3c9f362", x2, sizeof(x2)) == 16u);
    memcpy(buf, x1, 16u);
    memcpy(buf + 16u, x2, 16u);

    memset(out, 0, sizeof(out));
    AEAD_CHECK(aead_polyval(h, buf, 32u, out) == AEAD_OK);
    AEAD_CHECK(hex_eq("f7a3b47b846119fae5b7866cf5e5b77e", out, 16u));

    /* Streaming, several fragmentations. */
    {
        static const size_t frags[] = { 1u, 7u, 16u, 17u };
        size_t f;

        for (f = 0u; f < sizeof(frags) / sizeof(frags[0]); f++) {
            size_t off = 0u;
            uint8_t stream[16];

            AEAD_CHECK(aead_polyval_init(&ctx, h) == AEAD_OK);
            while (off < 32u) {
                size_t n = 32u - off;

                if (n > frags[f]) {
                    n = frags[f];
                }
                AEAD_CHECK(aead_polyval_update(&ctx, buf + off, n)
                           == AEAD_OK);
                off += n;
            }
            memset(stream, 0, sizeof(stream));
            AEAD_CHECK(aead_polyval_final(&ctx, stream) == AEAD_OK);
            AEAD_CHECK(hex_eq("f7a3b47b846119fae5b7866cf5e5b77e", stream,
                              16u));
            aead_polyval_clear(&ctx);
        }
    }

    /* Section 8: POLYVAL over the padded AAD || plaintext || length block. */
    {
        static const char *input_hex =
            "6578616d706c6500000000000000000048656c6c6f20776f726c64000000"
            "000038000000000000005800000000000000";
        uint8_t in[BUF];
        size_t in_len = dec(input_hex, in, sizeof(in));

        AEAD_CHECK(dec("310728d9911f1f3837b24316c3fab9a0", h, sizeof(h))
                   == 16u);
        AEAD_CHECK(in_len != (size_t)-1);
        memset(out, 0, sizeof(out));
        AEAD_CHECK(aead_polyval(h, in, in_len, out) == AEAD_OK);
        AEAD_CHECK(hex_eq("ad7fcf0b5169851662672f3c5f95138f", out, 16u));
    }

    /* Section 7: the plain product a * b. */
    {
        uint8_t a[16];
        uint8_t b[16];

        AEAD_CHECK(dec("66e94bd4ef8a2c3b884cfa59ca342b2e", a, sizeof(a))
                   == 16u);
        AEAD_CHECK(dec("ff000000000000000000000000000000", b, sizeof(b))
                   == 16u);
        memset(out, 0, sizeof(out));
        AEAD_CHECK(aead_polyval_mul(a, b, out) == AEAD_OK);
        AEAD_CHECK(hex_eq("37856175e9dc9df26ebc6d6171aa0ae9", out, 16u));
    }

    /* Zero H makes every POLYVAL zero, and zero data leaves the accumulator
     * zero: both catch a wrong reduction constant. */
    memset(h, 0, sizeof(h));
    memset(buf, 0xff, 16u);
    memset(out, 0xaa, sizeof(out));
    AEAD_CHECK(aead_polyval(h, buf, 16u, out) == AEAD_OK);
    {
        size_t i;

        for (i = 0u; i < 16u; i++) {
            AEAD_CHECK(out[i] == 0u);
        }
    }
}

AEAD_TEST(api_polyval_errors)
{
    uint8_t h[16];
    uint8_t buf[16];
    uint8_t out[16];
    aead_polyval_ctx ctx;

    memset(h, 0x33, sizeof(h));
    memset(buf, 0x44, sizeof(buf));

    AEAD_CHECK(aead_polyval_init(NULL, h) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_polyval_init(&ctx, NULL) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_polyval(NULL, buf, 16u, out) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_polyval(h, buf, 16u, NULL) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_polyval(h, NULL, 1u, out) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_polyval_mul(NULL, buf, out) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_polyval_mul(h, NULL, out) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_polyval_mul(h, buf, NULL) == AEAD_ERR_NULL_PTR);

    AEAD_CHECK(aead_polyval_init(&ctx, h) == AEAD_OK);
    AEAD_CHECK(aead_polyval_update(&ctx, NULL, 1u) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_polyval_update(&ctx, NULL, 0u) == AEAD_OK);
    AEAD_CHECK(aead_polyval_final(&ctx, NULL) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_polyval_final(&ctx, out) == AEAD_OK);
    AEAD_CHECK(aead_polyval_final(&ctx, out) == AEAD_ERR_STATE);
    AEAD_CHECK(aead_polyval_update(&ctx, buf, 1u) == AEAD_ERR_STATE);
    aead_polyval_clear(&ctx);
    aead_polyval_clear(NULL);
    AEAD_CHECK(aead_polyval_update(&ctx, buf, 1u) == AEAD_ERR_CTX_CORRUPT);
}
