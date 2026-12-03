/*
 * test_kdf_tls.c -- generic HMAC, HKDF, TLS PRF and the TLS 1.3 key schedule.
 *
 * Vector sources, all byte-exact:
 *
 *   HMAC      RFC 4231 sections 4.2-4.8 (cases 1-7; SHA-224/256/384/512).
 *             Case 5 is the 128-bit truncation case, compared as a prefix.
 *   HKDF      RFC 5869 appendix A.1-A.3 (SHA-256) and A.4-A.7 (SHA-1);
 *             SHA-384 and SHA-512 from `openssl kdf ... HKDF` (PRK via
 *             mode:EXTRACT_ONLY).
 *   TLS 1.2   Twelve `openssl kdf ... TLS1-PRF` vectors, which is exactly
 *             P_hash(secret, label || seed) from RFC 5246 section 5.  Secret
 *             lengths 0..100 and output lengths 7..255 cover the block
 *             boundaries and multi-block output; every label is a real
 *             handshake label.
 *   TLS 1.0   Eight vectors: `openssl kdf ... TLS1-PRF` on S1 (MD5) and S2
 *             (SHA-1), XORed per RFC 2246 section 5.  Cross-checked against
 *             Scapy's independent _tls_PRF implementation.
 *   TLS 1.3   RFC 8448 section 3 (simple 1-RTT, no PSK) and section 4
 *             (resumed 0-RTT, non-empty PSK): every early/handshake/master
 *             secret, both handshake and both application traffic secrets,
 *             the exporter and resumption masters, every traffic key and IV,
 *             the finished key and the "derived" and "resumption" labels.
 *             Plus eight SHA-384/SHA-512 Expand-Label vectors from
 *             `openssl kdf ... TLS13-KDF`.
 *
 * No libcrypto is linked: the s390x gate builds every tests/api/test_*.c and
 * the cross sysroot ships none, so the OpenSSL comparison is baked into the
 * vectors.  The TLS 1.0/1.1 half comes from scripts/gen_tls10_vectors.py;
 * every other group is transcribed from the `openssl kdf` invocations
 * quoted above.
 */
#include "hexio.h"
#include "runner.h"

#include <aead/aead_digest.h>
#include <aead/aead_kdf.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* RFC 8446 7.1: the context of the "derived" step is Transcript-Hash(""),
 * i.e. SHA-256 of the empty string. */
static const uint8_t empty_hash[32] = {
    0xe3, 0xb0, 0xc4, 0x42, 0x98, 0xfc, 0x1c, 0x14,
    0x9a, 0xfb, 0xf4, 0xc8, 0x99, 0x6f, 0xb9, 0x24,
    0x27, 0xae, 0x41, 0xe4, 0x64, 0x9b, 0x93, 0x4c,
    0xa4, 0x95, 0x99, 0x1b, 0x78, 0x52, 0xb8, 0x55
};

#define BIG 4096u

static size_t dec(const char *hex, uint8_t *buf, size_t cap)
{
    size_t n = 0u;

    if (hex == NULL) {
        return 0u;
    }
    if (aead_hex_decode(hex, buf, cap, &n) != 0) {
        AEAD_CHECK_MSG(0, "bad hex in test table");
        return 0u;
    }
    return n;
}

static void expect_hex(const char *what, const uint8_t *got, size_t got_len,
                       const char *want_hex)
{
    uint8_t want[BIG];
    size_t want_len = dec(want_hex, want, sizeof(want));

    if (got_len != want_len) {
        AEAD_CHECK_MSG(0, what);
        AEAD_CHECK_EQ_U64(got_len, want_len);
        return;
    }
    AEAD_CHECK_EQ_MEM(got, want, want_len);
}

/* Prefix comparison for RFC 4231 case 5 (the RFC truncates to 128 bits). */
static void expect_prefix_hex(const char *what, const uint8_t *got,
                              size_t got_len, const char *want_hex)
{
    uint8_t want[BIG];
    size_t want_len = dec(want_hex, want, sizeof(want));

    AEAD_CHECK_MSG(got_len >= want_len, what);
    if (got_len >= want_len) {
        AEAD_CHECK_EQ_MEM(got, want, want_len);
    }
}

/* ------------------------------------------------------------------ */
/* HMAC: RFC 4231                                                      */
/* ------------------------------------------------------------------ */

typedef struct hmac_kat {
    aead_digest_alg alg;
    const char *key_hex;
    const char *data_hex;
    const char *mac_hex;
    int truncated;
} hmac_kat;

static const hmac_kat hmac_cases[] = {    { AEAD_DIGEST_SHA224,      "0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b",      "4869205468657265",      "896fb1128abbdf196832107cd49df33f47b4b1169912ba4f53684b22",      0 },    { AEAD_DIGEST_SHA256,      "0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b",      "4869205468657265",      "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7",      0 },    { AEAD_DIGEST_SHA384,      "0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b",      "4869205468657265",      "afd03944d84895626b0825f4ab46907f15f9dadbe4101ec682aa034c7cebc59c"
      "faea9ea9076ede7f4af152e8b2fa9cb6",      0 },    { AEAD_DIGEST_SHA512,      "0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b",      "4869205468657265",      "87aa7cdea5ef619d4ff0b4241a1d6cb02379f4e2ce4ec2787ad0b30545e17cde"
      "daa833b7d6b8a702038b274eaea3f4e4be9d914eeb61f1702e696c203a126854",      0 },    { AEAD_DIGEST_SHA224,      "4a656665",      "7768617420646f2079612077616e7420666f72206e6f7468696e673f",      "a30e01098bc6dbbf45690f3a7e9e6d0f8bbea2a39e6148008fd05e44",      0 },    { AEAD_DIGEST_SHA256,      "4a656665",      "7768617420646f2079612077616e7420666f72206e6f7468696e673f",      "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843",      0 },    { AEAD_DIGEST_SHA384,      "4a656665",      "7768617420646f2079612077616e7420666f72206e6f7468696e673f",      "af45d2e376484031617f78d2b58a6b1b9c7ef464f5a01b47e42ec3736322445e"
      "8e2240ca5e69e2c78b3239ecfab21649",      0 },    { AEAD_DIGEST_SHA512,      "4a656665",      "7768617420646f2079612077616e7420666f72206e6f7468696e673f",      "164b7a7bfcf819e2e395fbe73b56e0a387bd64222e831fd610270cd7ea250554"
      "9758bf75c05a994a6d034f65f8f0e6fdcaeab1a34d4a6b4b636e070a38bce737",      0 },    { AEAD_DIGEST_SHA224,      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",      "dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd"
      "dddddddddddddddddddddddddddddddddddd",      "7fb3cb3588c6c1f6ffa9694d7d6ad2649365b0c1f65d69d1ec8333ea",      0 },    { AEAD_DIGEST_SHA256,      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",      "dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd"
      "dddddddddddddddddddddddddddddddddddd",      "773ea91e36800e46854db8ebd09181a72959098b3ef8c122d9635514ced565fe",      0 },    { AEAD_DIGEST_SHA384,      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",      "dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd"
      "dddddddddddddddddddddddddddddddddddd",      "88062608d3e6ad8a0aa2ace014c8a86f0aa635d947ac9febe83ef4e55966144b"
      "2a5ab39dc13814b94e3ab6e101a34f27",      0 },    { AEAD_DIGEST_SHA512,      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",      "dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd"
      "dddddddddddddddddddddddddddddddddddd",      "fa73b0089d56a284efb0f0756c890be9b1b5dbdd8ee81a3655f83e33b2279d39"
      "bf3e848279a722c806b485a47e67c807b946a337bee8942674278859e13292fb",      0 },    { AEAD_DIGEST_SHA224,      "0102030405060708090a0b0c0d0e0f10111213141516171819",      "cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd"
      "cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd",      "6c11506874013cac6a2abc1bb382627cec6a90d86efc012de7afec5a",      0 },    { AEAD_DIGEST_SHA256,      "0102030405060708090a0b0c0d0e0f10111213141516171819",      "cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd"
      "cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd",      "82558a389a443c0ea4cc819899f2083a85f0faa3e578f8077a2e3ff46729665b",      0 },    { AEAD_DIGEST_SHA384,      "0102030405060708090a0b0c0d0e0f10111213141516171819",      "cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd"
      "cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd",      "3e8a69b7783c25851933ab6290af6ca77a9981480850009cc5577c6e1f573b4e"
      "6801dd23c4a7d679ccf8a386c674cffb",      0 },    { AEAD_DIGEST_SHA512,      "0102030405060708090a0b0c0d0e0f10111213141516171819",      "cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd"
      "cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd",      "b0ba465637458c6990e5a8c5f61d4af7e576d97ff94b872de76f8050361ee3db"
      "a91ca5c11aa25eb4d679275cc5788063a5f19741120c4f2de2adebeb10a298dd",      0 },    { AEAD_DIGEST_SHA224,      "0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c",      "546573742057697468205472756e636174696f6e",      "0e2aea68a90c8d37c988bcdb9fca6fa8",      1 },    { AEAD_DIGEST_SHA256,      "0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c",      "546573742057697468205472756e636174696f6e",      "a3b6167473100ee06e0c796c2955552b",      1 },    { AEAD_DIGEST_SHA384,      "0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c",      "546573742057697468205472756e636174696f6e",      "3abf34c3503b2a23a46efc619baef897",      1 },    { AEAD_DIGEST_SHA512,      "0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c",      "546573742057697468205472756e636174696f6e",      "415fad6271580a531d4179bc891d87a6",      1 },    { AEAD_DIGEST_SHA224,      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaa",      "54657374205573696e67204c6172676572205468616e20426c6f636b2d53697a"
      "65204b6579202d2048617368204b6579204669727374",      "95e9a0db962095adaebe9b2d6f0dbce2d499f112f2d2b7273fa6870e",      0 },    { AEAD_DIGEST_SHA256,      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaa",      "54657374205573696e67204c6172676572205468616e20426c6f636b2d53697a"
      "65204b6579202d2048617368204b6579204669727374",      "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54",      0 },    { AEAD_DIGEST_SHA384,      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaa",      "54657374205573696e67204c6172676572205468616e20426c6f636b2d53697a"
      "65204b6579202d2048617368204b6579204669727374",      "4ece084485813e9088d2c63a041bc5b44f9ef1012a2b588f3cd11f05033ac4c6"
      "0c2ef6ab4030fe8296248df163f44952",      0 },    { AEAD_DIGEST_SHA512,      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaa",      "54657374205573696e67204c6172676572205468616e20426c6f636b2d53697a"
      "65204b6579202d2048617368204b6579204669727374",      "80b24263c7c1a3ebb71493c1dd7be8b49b46d1f41b4aeec1121b013783f8f352"
      "6b56d037e05f2598bd0fd2215d6a1e5295e64f73f63f0aec8b915a985d786598",      0 },    { AEAD_DIGEST_SHA224,      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaa",      "5468697320697320612074657374207573696e672061206c6172676572207468"
      "616e20626c6f636b2d73697a65206b657920616e642061206c61726765722074"
      "68616e20626c6f636b2d73697a6520646174612e20546865206b6579206e6565"
      "647320746f20626520686173686564206265666f7265206265696e6720757365"
      "642062792074686520484d414320616c676f726974686d2e",      "3a854166ac5d9f023f54d517d0b39dbd946770db9c2b95c9f6f565d1",      0 },    { AEAD_DIGEST_SHA256,      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaa",      "5468697320697320612074657374207573696e672061206c6172676572207468"
      "616e20626c6f636b2d73697a65206b657920616e642061206c61726765722074"
      "68616e20626c6f636b2d73697a6520646174612e20546865206b6579206e6565"
      "647320746f20626520686173686564206265666f7265206265696e6720757365"
      "642062792074686520484d414320616c676f726974686d2e",      "9b09ffa71b942fcb27635fbcd5b0e944bfdc63644f0713938a7f51535c3a35e2",      0 },    { AEAD_DIGEST_SHA384,      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaa",      "5468697320697320612074657374207573696e672061206c6172676572207468"
      "616e20626c6f636b2d73697a65206b657920616e642061206c61726765722074"
      "68616e20626c6f636b2d73697a6520646174612e20546865206b6579206e6565"
      "647320746f20626520686173686564206265666f7265206265696e6720757365"
      "642062792074686520484d414320616c676f726974686d2e",      "6617178e941f020d351e2f254e8fd32c602420feb0b8fb9adccebb82461e99c5"
      "a678cc31e799176d3860e6110c46523e",      0 },    { AEAD_DIGEST_SHA512,      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
      "aaaaaa",      "5468697320697320612074657374207573696e672061206c6172676572207468"
      "616e20626c6f636b2d73697a65206b657920616e642061206c61726765722074"
      "68616e20626c6f636b2d73697a6520646174612e20546865206b6579206e6565"
      "647320746f20626520686173686564206265666f7265206265696e6720757365"
      "642062792074686520484d414320616c676f726974686d2e",      "e37b6a775dc87dbaa4dfa9f96e5e3ffddebd71f8867289865df5a32d20cdc944"
      "b6022cac3c4982b10d5eeb55c3e4de15134676fb6de0446065c97440fa8c6a58",      0 },};
AEAD_TEST(kdf_hmac_rfc4231)
{
    uint8_t key[256];
    uint8_t data[256];
    uint8_t mac[64];
    size_t mac_len = 0u;
    size_t i;

    for (i = 0u; i < sizeof(hmac_cases) / sizeof(hmac_cases[0]); i++) {
        const hmac_kat *k = &hmac_cases[i];
        size_t key_len = dec(k->key_hex, key, sizeof(key));
        size_t data_len = dec(k->data_hex, data, sizeof(data));
        aead_status st;

        st = aead_hmac(k->alg, key, key_len, data, data_len, mac, sizeof(mac),
                       &mac_len);
        AEAD_CHECK_MSG(st == AEAD_OK, aead_digest_name(k->alg));
        AEAD_CHECK_EQ_U64(mac_len, aead_digest_out_bytes(k->alg));
        if (k->truncated != 0) {
            expect_prefix_hex("RFC 4231 truncated MAC", mac, mac_len,
                              k->mac_hex);
        } else {
            expect_hex("RFC 4231 MAC", mac, mac_len, k->mac_hex);
        }

        /* Streaming in two pieces must agree with the one-shot form. */
        {
            aead_hmac_ctx ctx;

            st = aead_hmac_init(&ctx, k->alg, key, key_len);
            AEAD_CHECK(st == AEAD_OK);
            st = aead_hmac_update(&ctx, data, data_len / 2u);
            AEAD_CHECK(st == AEAD_OK);
            st = aead_hmac_update(&ctx, data + data_len / 2u,
                                  data_len - data_len / 2u);
            AEAD_CHECK(st == AEAD_OK);
            st = aead_hmac_final(&ctx, mac, sizeof(mac), &mac_len);
            AEAD_CHECK(st == AEAD_OK);
            if (k->truncated != 0) {
                expect_prefix_hex("RFC 4231 truncated MAC (streamed)", mac,
                                  mac_len, k->mac_hex);
            } else {
                expect_hex("RFC 4231 MAC (streamed)", mac, mac_len,
                           k->mac_hex);
            }
            aead_hmac_clear(&ctx);
        }
    }
}

/* One-shot and streaming agree for every segmentation of the message. */
AEAD_TEST(kdf_hmac_streaming)
{
    static const size_t cuts[] = { 0u, 1u, 3u, 7u, 63u, 64u, 65u, 127u, 128u,
                                   200u };
    uint8_t key[80];
    uint8_t data[200];
    uint8_t want[64];
    uint8_t got[64];
    size_t want_len = 0u;
    size_t got_len = 0u;
    size_t i;
    aead_hmac_ctx ctx;
    aead_status st;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 13u + 5u);
    }
    for (i = 0u; i < sizeof(data); i++) {
        data[i] = (uint8_t)(i * 7u + 1u);
    }
    for (i = 0u; i < sizeof(cuts) / sizeof(cuts[0]); i++) {
        size_t cut = cuts[i];

        st = aead_hmac(AEAD_DIGEST_SHA384, key, sizeof(key), data,
                       sizeof(data), want, sizeof(want), &want_len);
        AEAD_CHECK(st == AEAD_OK);
        st = aead_hmac_init(&ctx, AEAD_DIGEST_SHA384, key, sizeof(key));
        AEAD_CHECK(st == AEAD_OK);
        st = aead_hmac_update(&ctx, data, cut);
        AEAD_CHECK(st == AEAD_OK);
        st = aead_hmac_update(&ctx, data + cut, sizeof(data) - cut);
        AEAD_CHECK(st == AEAD_OK);
        st = aead_hmac_final(&ctx, got, sizeof(got), &got_len);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_U64(got_len, want_len);
        AEAD_CHECK_EQ_MEM(got, want, want_len);
        /* final() twice is a state error, not a second MAC. */
        AEAD_CHECK(aead_hmac_final(&ctx, got, sizeof(got), &got_len)
                   == AEAD_ERR_STATE);
        aead_hmac_clear(&ctx);
    }
}

/* ------------------------------------------------------------------ */
/* HKDF: RFC 5869 and OpenSSL                                          */
/* ------------------------------------------------------------------ */

typedef struct hkdf_kat {
    aead_digest_alg alg;
    const char *ikm_hex;
    const char *salt_hex;    /* NULL = salt not provided */
    const char *info_hex;    /* NULL = empty info */
    const char *prk_hex;
    const char *okm_hex;
    size_t okm_len;
} hkdf_kat;

static const hkdf_kat hkdf_cases[] = {
    { AEAD_DIGEST_SHA256,
      "0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b",
      "000102030405060708090a0b0c",
      "f0f1f2f3f4f5f6f7f8f9",
      "077709362c2e32df0ddc3f0dc47bba6390b6c73bb50f9c3122ec844ad7c2b3e5",
      "3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf"
        "34007208d5b887185865",
      42u },
    { AEAD_DIGEST_SHA256,
      "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f"
        "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f"
        "404142434445464748494a4b4c4d4e4f",
      "606162636465666768696a6b6c6d6e6f707172737475767778797a7b7c7d7e7f"
        "808182838485868788898a8b8c8d8e8f909192939495969798999a9b9c9d9e9f"
        "a0a1a2a3a4a5a6a7a8a9aaabacadaeaf",
      "b0b1b2b3b4b5b6b7b8b9babbbcbdbebfc0c1c2c3c4c5c6c7c8c9cacbcccdcecf"
        "d0d1d2d3d4d5d6d7d8d9dadbdcdddedfe0e1e2e3e4e5e6e7e8e9eaebecedeeef"
        "f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff",
      "06a6b88c5853361a06104c9ceb35b45cef760014904671014a193f40c15fc244",
      "b11e398dc80327a1c8e7f78c596a49344f012eda2d4efad8a050cc4c19afa97c"
        "59045a99cac7827271cb41c65e590e09da3275600c2f09b8367793a9aca3db71"
        "cc30c58179ec3e87c14c01d5c1f3434f1d87",
      82u },
    { AEAD_DIGEST_SHA256,
      "0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b",
      "",
      "",
      "19ef24a32c717b167f33a91d6f648bdf96596776afdb6377ac434c1c293ccb04",
      "8da4e775a563c18f715f802a063c5a31b8a11f5c5ee1879ec3454e5f3c738d2d"
        "9d201395faa4b61a96c8",
      42u },
    { AEAD_DIGEST_SHA1,
      "0b0b0b0b0b0b0b0b0b0b0b",
      "000102030405060708090a0b0c",
      "f0f1f2f3f4f5f6f7f8f9",
      "9b6c18c432a7bf8f0e71c8eb88f4b30baa2ba243",
      "085a01ea1b10f36933068b56efa5ad81a4f14b822f5b091568a9cdd4f155fda2"
        "c22e422478d305f3f896",
      42u },
    { AEAD_DIGEST_SHA1,
      "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f"
        "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f"
        "404142434445464748494a4b4c4d4e4f",
      "606162636465666768696a6b6c6d6e6f707172737475767778797a7b7c7d7e7f"
        "808182838485868788898a8b8c8d8e8f909192939495969798999a9b9c9d9e9f"
        "a0a1a2a3a4a5a6a7a8a9aaabacadaeaf",
      "b0b1b2b3b4b5b6b7b8b9babbbcbdbebfc0c1c2c3c4c5c6c7c8c9cacbcccdcecf"
        "d0d1d2d3d4d5d6d7d8d9dadbdcdddedfe0e1e2e3e4e5e6e7e8e9eaebecedeeef"
        "f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff",
      "8adae09a2a307059478d309b26c4115a224cfaf6",
      "0bd770a74d1160f7c9f12cd5912a06ebff6adcae899d92191fe4305673ba2ffe"
        "8fa3f1a4e5ad79f3f334b3b202b2173c486ea37ce3d397ed034c7f9dfeb15c5e"
        "927336d0441f4c4300e2cff0d0900b52d3b4",
      82u },
    { AEAD_DIGEST_SHA1,
      "0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b",
      "",
      "",
      "da8c8a73c7fa77288ec6f5e7c297786aa0d32d01",
      "0ac1af7002b3d761d1e55298da9d0506b9ae52057220a306e07b6b87e8df21d0"
        "ea00033de03984d34918",
      42u },
    { AEAD_DIGEST_SHA1,
      "0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c",
      "",
      "",
      "2adccada18779e7c2077ad2eb19d3f3e731385dd",
      "2c91117204d745f3500d636a62f64f0ab3bae548aa53d423b0d1f27ebba6f5e5"
        "673a081d70cce7acfc48",
      42u }
};
AEAD_TEST(kdf_hkdf_rfc5869)
{
    uint8_t ikm[256];
    uint8_t salt[256];
    uint8_t info[256];
    uint8_t prk[64];
    uint8_t okm[BIG];
    size_t prk_len = 0u;
    size_t i;

    for (i = 0u; i < sizeof(hkdf_cases) / sizeof(hkdf_cases[0]); i++) {
        const hkdf_kat *k = &hkdf_cases[i];
        size_t ikm_len = dec(k->ikm_hex, ikm, sizeof(ikm));
        size_t salt_len = dec(k->salt_hex, salt, sizeof(salt));
        size_t info_len = dec(k->info_hex, info, sizeof(info));
        const uint8_t *salt_p = (k->salt_hex != NULL) ? salt : NULL;
        const uint8_t *info_p = (k->info_hex != NULL) ? info : NULL;
        size_t hash_len = aead_digest_out_bytes(k->alg);
        aead_status st;

        /* Both stages are pinned: RFC 5869 lists the PRK too. */
        st = aead_hkdf_extract(k->alg, salt_p, salt_len, ikm, ikm_len, prk,
                               sizeof(prk), &prk_len);
        AEAD_CHECK_MSG(st == AEAD_OK, aead_digest_name(k->alg));
        AEAD_CHECK_EQ_U64(prk_len, hash_len);
        expect_hex("HKDF PRK", prk, prk_len, k->prk_hex);

        st = aead_hkdf_expand(k->alg, prk, prk_len, info_p, info_len, okm,
                              k->okm_len);
        AEAD_CHECK_MSG(st == AEAD_OK, aead_digest_name(k->alg));
        expect_hex("HKDF OKM", okm, k->okm_len, k->okm_hex);

        /* One-shot HKDF must agree with extract-then-expand. */
        memset(okm, 0, sizeof(okm));
        st = aead_hkdf(k->alg, salt_p, salt_len, ikm, ikm_len, info_p,
                       info_len, okm, k->okm_len);
        AEAD_CHECK(st == AEAD_OK);
        expect_hex("HKDF OKM (one-shot)", okm, k->okm_len, k->okm_hex);
    }
}

/* ------------------------------------------------------------------ */
/* TLS 1.2 PRF                                                         */
/* ------------------------------------------------------------------ */

typedef struct tls12_kat {
    aead_digest_alg alg;
    const char *secret_hex;
    const char *label;
    const char *seed_hex;
    const char *out_hex;
    size_t out_len;
} tls12_kat;

static const tls12_kat tls12_cases[] = {    { AEAD_DIGEST_SHA256,      "",      "master secret",      "",      "e18608ec2453714e330879fa8e1d3f65",      16u },    { AEAD_DIGEST_SHA384,      "de",      "key expansion",      "7c",      "5a85352b2e6716b1cb541f28241faf39810680dd5e6814b9d5c9e081fb3a6337",      32u },    { AEAD_DIGEST_SHA512,      "55087dc17df31b4443076e16edcce7fb",      "client finished",      "36197ccb9281f0cb92ea656d3bdcc3811b4e53f82d7955760e9895c9b9d101f3",      "feb275dc7a722ba8b3bd66e88ffb8572e038eedb03688aa830d3f739588229bd"
      "8154e2f1ac69fac904cff8f701364f6f",      48u },    { AEAD_DIGEST_SHA256,      "56ab11e9d1c79e40817ff43d493f5934be7df952a5ecea33bac42f1a91f8a87b",      "server finished",      "1dc40ef861a14e9ba6e7f30aa566eef258cc175fcde73ad0eaf70d73e4c940fd"
      "db923534a677f5a3b8a15d964432af4a80a48aeca704b41dfc4e98327fe1eb37",      "48f67e06c518a876224dc169f48ecd7300dce92c592d7c42ae2f9416c65359ee"
      "99be724a61c4dbb26de48f789a40e703ffa457c2f3d43abd99e456410904899b",      64u },    { AEAD_DIGEST_SHA384,      "46379da8921f16cc5bc3e84054653548bff8c83aeb3926bc7d39d6c4d2232e36"
      "40f9432769a1ad516b42c82b4ee213de",      "client write key",      "08bff3bc23",      "9c2b44942e5cbcad2281568019b301b3ebe254a5",      20u },    { AEAD_DIGEST_SHA512,      "59444680829406216107186e11aafc13b5d603c3dc5e1f648e380042857407ff"
      "cf8f446ed9b490b26cffa39b7fc03b4951f54035d79d4549a717873a66d1882c",      "server write key",      "f79ec1e7cabc582c647226ddcc16a596f0",      "0afd1ed4aa99d06a9e39824df49f60657a9bc29e85131ffe2b46fcef22039dab"
      "a20f11f8c8a6a275834a09a9cd710bf1e423a6c981c388f0f56db8d1f608edf9"
      "09781e891363865c4d6bdbec8377e765",      80u },    { AEAD_DIGEST_SHA256,      "50574b250d07f1764c10a7826075a69cba21bcc6bd5bd09c7528cdcfe0108d0f"
      "c99ce838dbcc447ecfde63a92fe4793784bb5be26c68e9df961545064a742619"
      "9b",      "client write mac key",      "",      "03fc5c5cd306ebb944855d0a88",      13u },    { AEAD_DIGEST_SHA384,      "e4721dbc5e2cc2192850e24c3d137c0f3ae787603cb0464cbb663f9e46561fdc"
      "cd044eb37ee50b8b931a7d709713ee75f490e9878383beed054c118629c53fd3"
      "0fbaffbd54aba83cf8d3974fc91a55d5",      "extended master secret",      "1e54a2cb565d3e03e2790426b6890b7cb35eccb3f0e7469826cb8bbe27c65bce"
      "b5254ea16ee9b4dfab56b6a45d4389f9",      "3ecafa1cd04591a87bfaacb45b3fc771e8e5784461cee0bedb75143943946fb0"
      "dcab8ac2ce30345d4f2787937709bb42313a519b0f98e3f058724109e1c9acc9"
      "d2cafc060dba95bd9f70dc8555193297fe8b3a4aceddae711a0b0f14f1db6e2a",      96u },    { AEAD_DIGEST_SHA512,      "575b39a21d37964332f3fc823a",      "master secret",      "4e41b3ec0727b1caf5",      "eb9fb79d6bfd71",      7u },    { AEAD_DIGEST_SHA256,      "61dadb152080d4f6398e05e0f0d54bfadc91115870ea9e3026fe2213ffdaca",      "key expansion",      "08253dfde3ba11660b7b8bd0",      "7c14ecb5fa3a6cf3ba40aae8b97950d7644251a5f81a42a04451873dde367ca7"
      "8b",      33u },    { AEAD_DIGEST_SHA384,      "47b289f46384d5",      "client finished",      "9d1ecd",      "05b0ec8a3467f1305c3f805606743b0972027582246b1d38e3f12e10783b516f"
      "5e7bdd941796b8d207c4748b7c1baec48073c9c1341071efbe6379a5e5b43c1e"
      "d298b91c722167981edb9f566e43c1b8fbb303c765617c5aee616a9d48225075"
      "7d0740e7c9cc1562328c582cfd57b2a01691e95f79d38f72c75f6748ef4418f4"
      "b2f4a81f121c158a6bd9a3732cff8fdaad726fb53d5de9dafdd65b8e312800f4"
      "6fab0b49b643b892a90a60005d91b9286d4210588bcc72d13ace5c0e6c2d0f4e"
      "22a93b40f15b2be5be5c844d338f197cffe20c214f3639068c69b899aa452aeb"
      "f839007be21d6fdef7ef5f6fcee9922b1fbb8e3fa747c111921783524035eb",      255u },    { AEAD_DIGEST_SHA512,      "abc9b52ce5959f8df4f4fcb62729e1692d7611d2eb606854b6f0e7350c9cfabf"
      "e20d807e077438460f042022b1ce8657976bc034ddf1c6d93a773c0d1cd11de6"
      "66534daaa6ec8335a1d59365f05c2ee0db6e6b57287b9f6b4bf61b580741987e"
      "a374cf5d",      "server finished",      "090199c8799f0d224ce0ee8bb495ddfc34297beb6eb14cc18537ac8b57054f5e"
      "ee9aedbfcf3bf2c350d35f9f615569ccddb101737a530d422541db0834edeb38",      "de73dc5e1c486ce1f7ac62be2f5452581bcebfb955fd8becb8a02652ef29ad30"
      "568b68b813522355c53c19749b4b745811aaa522d5c0f114ed91882363918dfe"
      "97c50baaae1116ce3b35a033a7aeaba5409e993ef19d3f9d8285e83a1c390868"
      "e1bf4ba57ba490bb63a8b3812a38eff3bf38bf115e138f9e70b2c8b5f3a16492",      128u },};
AEAD_TEST(kdf_tls12_prf)
{
    uint8_t secret[256];
    uint8_t seed[256];
    uint8_t out[BIG];
    uint8_t again[BIG];
    size_t i;

    for (i = 0u; i < sizeof(tls12_cases) / sizeof(tls12_cases[0]); i++) {
        const tls12_kat *k = &tls12_cases[i];
        size_t secret_len = dec(k->secret_hex, secret, sizeof(secret));
        size_t seed_len = dec(k->seed_hex, seed, sizeof(seed));
        aead_status st;

        st = aead_tls12_prf(k->alg, secret, secret_len, k->label, seed,
                            seed_len, out, k->out_len);
        AEAD_CHECK_MSG(st == AEAD_OK, k->label);
        expect_hex("TLS 1.2 PRF (openssl TLS1-PRF)", out, k->out_len,
                   k->out_hex);

        /* P_hash keeps no state, so a repeat must be bit-identical. */
        st = aead_tls12_prf(k->alg, secret, secret_len, k->label, seed,
                            seed_len, again, k->out_len);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(again, out, k->out_len);

        /* A longer request must extend, not change, the prefix. */
        st = aead_tls12_prf(k->alg, secret, secret_len, k->label, seed,
                            seed_len, again, k->out_len + 16u);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(again, out, k->out_len);
    }
}

/* ------------------------------------------------------------------ */
/* TLS 1.0 PRF                                                         */
/* ------------------------------------------------------------------ */

typedef struct tls10_kat {
    const char *secret_hex;
    const char *label;
    const char *seed_hex;
    size_t out_len;
    const char *out_hex;
} tls10_kat;

static const tls10_kat tls10_cases[] = {    { "",      "master secret",      "",      16u,      "a6746422449b293ff890f5d32c151889" },    { "a8",      "key expansion",      "a4",      32u,      "7829557f3813c13eef720dc963aa7c9c45582ba934f42aec92bbc1b67279065b" },    { "0bbb",      "client finished",      "d5ec40c0dea97e781415370511d68d9520e0fa3393440d4fd21aecb6fff8071c",      48u,      "b1e95cdd369fa98592cc00a714a067424d5a6f43e09c7ef31113960903e2d79d"
      "666f5bc54d54a32be8fd4c05ae665e7e" },    { "c8144bfe855e69747e260b6aa338a8",      "server finished",      "7442e28d2fb02b8eae5815d6b718eabdabdb82397be86aeda434b336634d6c0a"
      "b514d23f7af70cc959c2f013968a4f072e85573e1f53ebe5ae6fa97f8e41e900",      64u,      "c3352b0b62ff2699817bdfc6bd60f358633b8cf0e058b838d13c00cfb55f9e46"
      "ed6ec8c4fa61144c782c1f91c2e0d8d83a1183d6bd10bdc8d901c52259651eb2" },    { "75e814701f4847cf81416a12d8cb592e",      "client write key",      "8fb9f8e5ba",      13u,      "e9f3ad373721aa3da839e422ab" },    { "3aa995bef57b934722c92391e9a7c7e264",      "server write key",      "0799f9111093c7580564d43c74b6884474",      80u,      "cd584a201733466fd7107f3ea46cba89feecd13d022813e094e3b6e710daa7c1"
      "133a7ebe547044c5f43df985d385bc0713e72a2a88b81c4bb7037fcf007e0aa2"
      "066e230e0aaf57a9addc21d1608fdec5" },    { "e7138b898444f1b11c011f82e7e48a0ac2d49375479e8ac9894a0226612c8386"
      "82d565c738e8276d8d1062bc3fb8f4ad",      "client write mac key",      "",      7u,      "2759dfd5377867" },    { "822e897e5f637ed80df96c7efbe3f02f8f4f91c1f5e3be49dc40726efeb661",      "extended master secret",      "ef19f5102c737e2c7d8c44ac65fec868b30c63f1a0d73492a8b26321bcb757f9"
      "133e2d7b194ea08a06fca8e204a4fa28",      96u,      "ec273118a27674da0f2bd6c412bb57aed8942c11bbc8b3cf013b2d4556a1dbfc"
      "99bc0c7dd9a612cb5c5687a08735996e73896d95e77180b5006281589f8750ba"
      "dcef1852a55dc9d2bd8230518556bb3ce5c481515d8e1d5a4289c1c57cb39ce9" },};
AEAD_TEST(kdf_tls10_prf)
{
    uint8_t secret[128];
    uint8_t seed[128];
    uint8_t out[BIG];
    size_t i;

    for (i = 0u; i < sizeof(tls10_cases) / sizeof(tls10_cases[0]); i++) {
        const tls10_kat *k = &tls10_cases[i];
        size_t secret_len = dec(k->secret_hex, secret, sizeof(secret));
        size_t seed_len = dec(k->seed_hex, seed, sizeof(seed));
        aead_status st;

        st = aead_tls10_prf(secret, secret_len, k->label, seed, seed_len, out,
                            k->out_len);
        AEAD_CHECK_MSG(st == AEAD_OK, k->label);
        expect_hex("TLS 1.0 PRF", out, k->out_len, k->out_hex);
    }
}

/* ------------------------------------------------------------------ */
/* TLS 1.3: RFC 8448 section 3 (simple 1-RTT handshake, no PSK)        */
/* ------------------------------------------------------------------ */

AEAD_TEST(kdf_tls13_rfc8448_1rtt)
{
    uint8_t early[64];
    uint8_t derived[64];
    uint8_t hs[64];
    uint8_t master[64];
    uint8_t secret[64];
    uint8_t key[64];
    uint8_t iv[64];
    uint8_t shared[64];
    uint8_t thash_sh[64];
    uint8_t thash_ap[64];
    uint8_t thash_res[64];
    uint8_t res_master[64];
    uint8_t ticket_nonce[2] = { 0x00u, 0x00u };
    size_t shared_len = dec("8bd4054fb55b9d63fdfbacf9f04b9f0d35e6d63f537563efd46272900f89492d", shared, sizeof(shared));
    size_t sh_len = dec("860c06edc07858ee8e78f0e7428c58edd6b43f2ca3e6e95f02ed063cf0e1cad8", thash_sh, sizeof(thash_sh));
    size_t ap_len = dec("9608102a0f1ccc6db6250b7b7e417b1a000eaada3daae4777a7686c9ff83df13", thash_ap, sizeof(thash_ap));
    size_t res_len = dec("209145a96ee8e2a122ff810047cc952684658d6049e86429426db87c54ad143d", thash_res, sizeof(thash_res));
    aead_status st;

    /* extract secret "early": salt 0, IKM 32 zero bytes (no PSK). */
    st = aead_tls13_early_secret(AEAD_DIGEST_SHA256, NULL, 0u, early);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 early secret", early, 32u, "33ad0a1c607ec03b09e6cd9893680ce210adf300aa1f2660e1b22e10f170f92a");

    /* Derive-Secret(Early, "derived", "") over the empty transcript. */
    st = aead_tls13_derive_secret(AEAD_DIGEST_SHA256, early, 32u, "derived",
                                  empty_hash, 32u, derived, 32u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 derived (early)", derived, 32u, "6f2615a108c702c5678f54fc9dbab69716c076189c48250cebeac3576c3611ba");

    st = aead_tls13_handshake_secret(AEAD_DIGEST_SHA256, early, shared,
                                     shared_len, hs);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 handshake secret", hs, 32u, "1dc826e93606aa6fdc0aadc12f741b01046aa6b99f691ed221a9f0ca043fbeac");

    st = aead_tls13_derive_secret(AEAD_DIGEST_SHA256, hs, 32u, "c hs traffic",
                                  thash_sh, sh_len, secret, 32u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 c hs traffic", secret, 32u, "b3eddb126e067f35a780b3abf45e2d8f3b1a950738f52e9600746a0e27a55a21");
    st = aead_tls13_traffic_keys(AEAD_DIGEST_SHA256, secret, NULL, key,
                                 16u, iv, 12u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 client hs key", key, 16u, "dbfaa693d1762c5b666af5d950258d01");
    expect_hex("RFC 8448 client hs iv", iv, 12u, "5bd3c71b836e0b76bb73265f");

    st = aead_tls13_derive_secret(AEAD_DIGEST_SHA256, hs, 32u, "s hs traffic",
                                  thash_sh, sh_len, secret, 32u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 s hs traffic", secret, 32u, "b67b7d690cc16c4e75e54213cb2d37b4e9c912bcded9105d42befd59d391ad38");
    st = aead_tls13_traffic_keys(AEAD_DIGEST_SHA256, secret, "key", key,
                                 16u, iv, 12u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 server hs key", key, 16u, "3fce516009c21727d0f2e4e86ee403bc");
    expect_hex("RFC 8448 server hs iv", iv, 12u, "5d313eb2671276ee13000b30");

    /* Finished key = Expand-Label(s hs traffic, "finished", "", 32). */
    st = aead_tls13_hkdf_expand_label(AEAD_DIGEST_SHA256, secret, 32u,
                                      "finished", NULL, 0u, key, 32u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 server finished key", key, 32u, "008d3b66f816ea559f96b537e885c31fc068bf492c652f01f288a1d8cdc19fc8");

    st = aead_tls13_derive_secret(AEAD_DIGEST_SHA256, hs, 32u, "derived",
                                  empty_hash, 32u, derived, 32u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 derived (handshake)", derived, 32u, "43de77e0c77713859a944db9db2590b53190a65b3ee2e4f12dd7a0bb7ce254b4");

    st = aead_tls13_master_secret(AEAD_DIGEST_SHA256, hs, master);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 master secret", master, 32u, "18df06843d13a08bf2a449844c5f8a478001bc4d4c627984d5a41da8d0402919");

    st = aead_tls13_derive_secret(AEAD_DIGEST_SHA256, master, 32u,
                                  "c ap traffic", thash_ap, ap_len, secret,
                                  32u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 c ap traffic", secret, 32u, "9e40646ce79a7f9dc05af8889bce6552875afa0b06df0087f792ebb7c17504a5");
    st = aead_tls13_traffic_keys(AEAD_DIGEST_SHA256, secret, NULL, key,
                                 16u, iv, 12u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 client ap key", key, 16u, "17422dda596ed5d9acd890e3c63f5051");
    expect_hex("RFC 8448 client ap iv", iv, 12u, "5b78923dee08579033e523d9");

    st = aead_tls13_derive_secret(AEAD_DIGEST_SHA256, master, 32u,
                                  "s ap traffic", thash_ap, ap_len, secret,
                                  32u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 s ap traffic", secret, 32u, "a11af9f05531f856ad47116b45a950328204b4f44bfb6b3a4b4f1f3fcb631643");
    st = aead_tls13_traffic_keys(AEAD_DIGEST_SHA256, secret, NULL, key,
                                 16u, iv, 12u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 server ap key", key, 16u, "9f02283b6c9c07efc26bb9f2ac92e356");
    expect_hex("RFC 8448 server ap iv", iv, 12u, "cf782b88dd83549aadf1e984");

    st = aead_tls13_derive_secret(AEAD_DIGEST_SHA256, master, 32u,
                                  "exp master", thash_ap, ap_len, secret, 32u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 exp master", secret, 32u, "fe22f881176eda18eb8f44529e6792c50c9a3f89452f68d8ae311b4309d3cf50");

    st = aead_tls13_derive_secret(AEAD_DIGEST_SHA256, master, 32u,
                                  "res master", thash_res, res_len, res_master,
                                  32u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 res master", res_master, 32u, "7df235f2031d2a051287d02b0241b0bfdaf86cc856231f2d5aba46c434ec196c");

    /* Resumption PSK = Expand-Label(res master, "resumption", ticket_nonce).
     * The ticket nonce in RFC 8448 section 3 is 00 00, not the empty string. */
    st = aead_tls13_hkdf_expand_label(AEAD_DIGEST_SHA256, res_master, 32u,
                                      "resumption", ticket_nonce,
                                      sizeof(ticket_nonce), key, 32u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 resumption PSK", key, 32u, "4ecd0eb6ec3b4d87f5d6028f922ca4c5851a277fd41311c9e62d2c9492e1c4f3");
}
/* ------------------------------------------------------------------ */
/* TLS 1.3: RFC 8448 section 4 (resumed 0-RTT handshake, non-empty PSK) */
/* ------------------------------------------------------------------ */

AEAD_TEST(kdf_tls13_rfc8448_0rtt)
{
    uint8_t early[64];
    uint8_t hs[64];
    uint8_t master[64];
    uint8_t secret[64];
    uint8_t key[64];
    uint8_t iv[64];
    uint8_t psk[64];
    uint8_t shared[64];
    uint8_t thash_e[64];
    uint8_t thash_sh[64];
    uint8_t thash_ap[64];
    uint8_t derived[64];
    size_t psk_len = dec("4ecd0eb6ec3b4d87f5d6028f922ca4c5851a277fd41311c9e62d2c9492e1c4f3", psk, sizeof(psk));
    size_t shared_len = dec("f44194756ff9ec9d25180635d66ea6824c6ab3bf179977be37f723570e7ccb2e", shared, sizeof(shared));
    size_t e_len = dec("08ad0fa05d7c7233b1775ba2ff9f4c5b8b59276b7f227f13a976245f5d960913", thash_e, sizeof(thash_e));
    size_t sh_len = dec("f736cb34fe25e701551bee6fd24c1cc7102a7daf9405cb15d97aafe16f757d03", thash_sh, sizeof(thash_sh));
    size_t ap_len = dec("b0aeffc46a2cfe33114e6fd7d51f9f04b1ca3c497dab08934a774a9d9ad7dbf3", thash_ap, sizeof(thash_ap));
    aead_tls13_key_schedule sched;
    aead_status st;

    st = aead_tls13_schedule_init(&sched, AEAD_DIGEST_SHA256, psk, psk_len);
    AEAD_CHECK(st == AEAD_OK);
    st = aead_tls13_schedule_secret(&sched, AEAD_TLS13_STAGE_EARLY, early,
                                    sizeof(early), NULL);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 (0-RTT) early secret", early, 32u, "9b2188e9b2fc6d64d71dc329900e20bb41915000f678aa839cbb797cb7d8332c");

    /* A later stage cannot be read before it has been reached. */
    AEAD_CHECK(aead_tls13_schedule_secret(&sched, AEAD_TLS13_STAGE_HANDSHAKE,
                                          secret, sizeof(secret), NULL)
               == AEAD_ERR_STATE);
    AEAD_CHECK(aead_tls13_schedule_master(&sched) == AEAD_ERR_STATE);

    /* Client early traffic secret and the 0-RTT write keys. */
    st = aead_tls13_derive_secret(AEAD_DIGEST_SHA256, early, 32u,
                                  "c e traffic", thash_e, e_len, secret, 32u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 (0-RTT) c e traffic", secret, 32u, "3fbbe6a60deb66c30a32795aba0eff7eaa10105586e7be5c09678d63b6caab62");
    st = aead_tls13_traffic_keys(AEAD_DIGEST_SHA256, secret, NULL, key,
                                 16u, iv, 12u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 (0-RTT) early key", key, 16u, "920205a5b7bf2115e6fc5c2942834f54");
    expect_hex("RFC 8448 (0-RTT) early iv", iv, 12u, "6d475f0993c8e564610db2b9");

    st = aead_tls13_derive_secret(AEAD_DIGEST_SHA256, early, 32u,
                                  "e exp master", thash_e, e_len, secret, 32u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 (0-RTT) e exp master", secret, 32u, "b2026866610937d7423e5be90862ccf24c0e6091186d34f812089ff5be2ef7df");

    st = aead_tls13_derive_secret(AEAD_DIGEST_SHA256, early, 32u, "derived",
                                  empty_hash, 32u, derived, 32u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 (0-RTT) derived (early)", derived, 32u, "5f1790bbd82c5e7d376ed2e1e52f8e6038c9346db61b43be9a52f77ef3998e80");

    /* Handshake secret, from the PSK-derived early secret. */
    st = aead_tls13_schedule_handshake(&sched, shared, shared_len);
    AEAD_CHECK(st == AEAD_OK);
    st = aead_tls13_schedule_secret(&sched, AEAD_TLS13_STAGE_HANDSHAKE, hs,
                                    sizeof(hs), NULL);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 (0-RTT) handshake secret", hs, 32u, "005cb112fd8eb4ccc623bb88a07c64b3ede1605363fc7d0df8c7ce4ff0fb4ae6");
    /* The helper must agree with the state machine. */
    st = aead_tls13_handshake_secret(AEAD_DIGEST_SHA256, early, shared,
                                     shared_len, secret);
    AEAD_CHECK(st == AEAD_OK);
    AEAD_CHECK_EQ_MEM(secret, hs, 32u);
    AEAD_CHECK(aead_tls13_schedule_handshake(&sched, shared, shared_len)
               == AEAD_ERR_STATE);

    st = aead_tls13_derive_secret(AEAD_DIGEST_SHA256, hs, 32u, "c hs traffic",
                                  thash_sh, sh_len, secret, 32u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 (0-RTT) c hs traffic", secret, 32u, "2faac08f851d35fea3604fcb4de82dc62c9b164a70974d0462e27f1ab278700f");
    st = aead_tls13_traffic_keys(AEAD_DIGEST_SHA256, secret, NULL, key,
                                 16u, iv, 12u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 (0-RTT) client hs key", key, 16u, "b1530806f4adfeac83f1413032bbfa82");
    expect_hex("RFC 8448 (0-RTT) client hs iv", iv, 12u, "eb50c16be7654abf99dd06d9");

    st = aead_tls13_derive_secret(AEAD_DIGEST_SHA256, hs, 32u, "s hs traffic",
                                  thash_sh, sh_len, secret, 32u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 (0-RTT) s hs traffic", secret, 32u, "fe927ae271312e8bf0275b581c54eef020450dc4ecffaa05a1a35d27518e7803");
    st = aead_tls13_traffic_keys(AEAD_DIGEST_SHA256, secret, NULL, key,
                                 16u, iv, 12u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 (0-RTT) server hs key", key, 16u, "27c6bdc0a3dcea39a47326d79bc9e4ee");
    expect_hex("RFC 8448 (0-RTT) server hs iv", iv, 12u, "9569ecdd4d0536705e9ef725");

    st = aead_tls13_derive_secret(AEAD_DIGEST_SHA256, hs, 32u, "derived",
                                  empty_hash, 32u, derived, 32u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 (0-RTT) derived (handshake)", derived, 32u, "e2f16030251df0874ba19b9aba257610bc6d531c1dd206df0ca6e84ae2a26742");

    st = aead_tls13_schedule_master(&sched);
    AEAD_CHECK(st == AEAD_OK);
    st = aead_tls13_schedule_secret(&sched, AEAD_TLS13_STAGE_MASTER, master,
                                    sizeof(master), NULL);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 (0-RTT) master secret", master, 32u, "e2d32d4ed66dd37897a0e80c84107503ce58bf8aad4cb55a5002d77ecb890ece");
    st = aead_tls13_master_secret(AEAD_DIGEST_SHA256, hs, secret);
    AEAD_CHECK(st == AEAD_OK);
    AEAD_CHECK_EQ_MEM(secret, master, 32u);

    st = aead_tls13_derive_secret(AEAD_DIGEST_SHA256, master, 32u,
                                  "c ap traffic", thash_ap, ap_len, secret,
                                  32u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 (0-RTT) c ap traffic", secret, 32u, "2abbf2b8e381d23dbebe1dd2a7d16a8bf484cb4950d23fb7fb7fa8547062d9a1");
    st = aead_tls13_traffic_keys(AEAD_DIGEST_SHA256, secret, NULL, key,
                                 16u, iv, 12u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 (0-RTT) client ap key", key, 16u, "3cf122f301c6358ca7989553250efd72");
    expect_hex("RFC 8448 (0-RTT) client ap iv", iv, 12u, "ab1aec26aa78b8fc1176b9ac");

    st = aead_tls13_derive_secret(AEAD_DIGEST_SHA256, master, 32u,
                                  "s ap traffic", thash_ap, ap_len, secret,
                                  32u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 (0-RTT) s ap traffic", secret, 32u, "cc21f1bf8feb7dd5fa505bd9c4b468a9984d554a993dc49e6d285598fb672691");
    st = aead_tls13_traffic_keys(AEAD_DIGEST_SHA256, secret, NULL, key,
                                 16u, iv, 12u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 (0-RTT) server ap key", key, 16u, "e857c690a34c5a9129d833619684f95e");
    expect_hex("RFC 8448 (0-RTT) server ap iv", iv, 12u, "0685d6b561aab9ef1013faf9");

    st = aead_tls13_derive_secret(AEAD_DIGEST_SHA256, master, 32u,
                                  "exp master", thash_ap, ap_len, secret, 32u);
    AEAD_CHECK(st == AEAD_OK);
    expect_hex("RFC 8448 (0-RTT) exp master", secret, 32u, "3fd93d4ffddc98e64b14dd107aedf8ee4add23f4510f58a4592d0b201bee56b4");

    aead_tls13_schedule_clear(&sched);
}

/* ------------------------------------------------------------------ */
/* TLS 1.3 Expand-Label: SHA-384 / SHA-512 (openssl TLS13-KDF)          */
/* ------------------------------------------------------------------ */

typedef struct expand_kat {
    aead_digest_alg alg;
    const char *secret_hex;
    const char *label;
    const char *context_hex;
    size_t out_len;
    const char *out_hex;
} expand_kat;

static const expand_kat expand_cases[] = {    { AEAD_DIGEST_SHA384,      "bc650bfc3738239267dcad613ab91f465ff1b8032e7af6c0a2275c68c57edfdd"
      "00d75929bddfff7d34068b3bef75fc68",      "c hs traffic",      "4383bbfcc6ec43c0598dbdf2e25d7b7161a12dcb61cf2b916fd3387a73ab7d05"
      "6e5a3601dbe6899a6b235fb084cfd0b4",      48u,      "6ae5ccae5c30d2952791ad942938c4f249d095f62e3821d558b19e5a325e3185"
      "c2ee4454315a9b4d002813734f127290" },    { AEAD_DIGEST_SHA384,      "ed8f1945c7ca3504269cce4677c318f29182b0c40698f2e8dfbd6074695f54d6"
      "503a9dbc787d652a8549198bee175e72",      "key",      "",      32u,      "e8028bdcb998c29359bff020472de2af9a4656ef8ecc280d02058da6b50c2b65" },    { AEAD_DIGEST_SHA384,      "3e4c554fb6412e38fb0ffdc571272b9e2d5f9948a1cb0599b8b4754efc5aa414"
      "b624583ddd35bb3709537c9b80afe2fb",      "iv",      "",      12u,      "36edf71f3e8ac93c432cefd4" },    { AEAD_DIGEST_SHA384,      "a9cd7618a74fee6b24853a07e167cad107f149a24ec94d72058c2560f66fec5e"
      "a7aa5681bb4c9ac0ef6045144c156e11",      "finished",      "",      48u,      "fd4de51a3c74e429a81a92261d4da91a38aa818e29afea12ed2bfda73f884c0c"
      "746410dd7043b2ff7cc77a9f656530f2" },    { AEAD_DIGEST_SHA512,      "be145e24933995efae7efff4071f001a728c7f0c7d1a060b0c543aa4fa03bafb"
      "4dd8efb33812065581bae102506e52b5dedfa10c8ccba2987d7f095252d099e7",      "c ap traffic",      "92f6fde28eb06e77dec0985895fe4160e8cdd8b4e93e6b8ab92f0e101324b1f4"
      "074eed6db6bf5790d6068a668501e7b4d269695746a807476b906b5709912edf",      64u,      "9cd171c67a58d560b9548fb93e3310965c4789a4b486d03e61900a578ec1b35f"
      "9072fc005169a901a188d1fb90abc1adc886b9e7ffc4f030f76c51d1b38f2b85" },    { AEAD_DIGEST_SHA512,      "ce4ce6102e6d736b001633cc0ac159ed6dc9f5b0fbed578d006bc6aa681a38cb"
      "fdf29c9233ba85cfa34970c96eb999648529f705820eee5a06b8963b406624a2",      "key",      "",      32u,      "4727fdcfa071a9bb8301f0bfbf1672641d80e9154226783a73976d0c41a0d59d" },    { AEAD_DIGEST_SHA384,      "06f6d70ad259ce3c791d0728606f6a7153f3efaac413b372d07a794990eff3b5"
      "b9d441e55316686a4bed1cb2fef3efa9",      "derived",      "",      48u,      "bcbe02d0e751dc111845e41bc86803351e9683cb943e3331c4a06d611ad4933e"
      "33713f32994f7afe15fcd9f5d2d3aeb1" },    { AEAD_DIGEST_SHA384,      "823f524df87bf2ebfa192e805eaf95b9dc7a051a4bf581839ec759344b593216"
      "035b10ad6c1ab11e1a414c6777b0ecb6",      "e exp master",      "1a0bc182aca93ca5b7a97bb0b0114ea9196b640cb2cfca7b741811e1db5dd0c7",      48u,      "2adf517cd363a3474b8d13703311e8c0209f657d1ce3e343d831550963dd01b7"
      "55b2ac1cd43cf1144a23c0c983865849" },};
AEAD_TEST(kdf_tls13_expand_label_openssl)
{
    uint8_t secret[128];
    uint8_t context[128];
    uint8_t out[BIG];
    size_t i;

    for (i = 0u; i < sizeof(expand_cases) / sizeof(expand_cases[0]); i++) {
        const expand_kat *k = &expand_cases[i];
        size_t secret_len = dec(k->secret_hex, secret, sizeof(secret));
        size_t ctx_len = dec(k->context_hex, context, sizeof(context));
        const uint8_t *ctx = (k->context_hex != NULL) ? context : NULL;
        aead_status st;

        st = aead_tls13_hkdf_expand_label(k->alg, secret, secret_len, k->label,
                                          ctx, ctx_len, out, k->out_len);
        AEAD_CHECK_MSG(st == AEAD_OK, k->label);
        expect_hex("TLS 1.3 Expand-Label", out, k->out_len, k->out_hex);
    }
}

/* ------------------------------------------------------------------ */
/* Negative / contract tests                                           */
/* ------------------------------------------------------------------ */

AEAD_TEST(kdf_contract_errors)
{
    uint8_t buf[BIG];
    uint8_t prk[64];
    uint8_t mac[64];
    size_t len = 0u;
    aead_hmac_ctx hctx;
    aead_status st;

    /* Algorithm gates: an XOF has no HMAC, and NONE/COUNT are out of range. */
    AEAD_CHECK_EQ_U64(aead_hmac_ctx_bytes(AEAD_DIGEST_SHAKE128), 0u);
    AEAD_CHECK_EQ_U64(aead_hmac_ctx_bytes(AEAD_DIGEST_SHAKE256), 0u);
    AEAD_CHECK_EQ_U64(aead_hmac_ctx_bytes(AEAD_DIGEST_NONE), 0u);
    AEAD_CHECK_EQ_U64(aead_hmac_ctx_bytes(AEAD_DIGEST_COUNT), 0u);
    AEAD_CHECK(aead_hmac_ctx_bytes(AEAD_DIGEST_SHA256) <= AEAD_HMAC_CTX_BYTES);
    AEAD_CHECK(aead_hmac_ctx_bytes(AEAD_DIGEST_SHA512) <= AEAD_HMAC_CTX_BYTES);
    AEAD_CHECK(aead_hmac_ctx_bytes(AEAD_DIGEST_MD5) <= AEAD_HMAC_CTX_BYTES);
    AEAD_CHECK(aead_hmac_init(&hctx, AEAD_DIGEST_SHAKE128, buf, 1u)
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_hmac_init(NULL, AEAD_DIGEST_SHA256, buf, 1u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_hmac_init(&hctx, AEAD_DIGEST_SHA256, NULL, 1u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_hmac(AEAD_DIGEST_SHA256, NULL, 0u, NULL, 0u, NULL,
                         sizeof(mac), &len) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_hmac(AEAD_DIGEST_SHA256, NULL, 0u, NULL, 0u, mac, 31u,
                         &len) == AEAD_ERR_BUFFER_TOO_SMALL);
    /* An empty key and an empty message are legal. */
    AEAD_CHECK(aead_hmac(AEAD_DIGEST_SHA256, NULL, 0u, NULL, 0u, mac,
                         sizeof(mac), &len) == AEAD_OK);
    AEAD_CHECK_EQ_U64(len, 32u);
    AEAD_CHECK(aead_hmac_update(&hctx, buf, 1u) == AEAD_ERR_CTX_CORRUPT);
    aead_hmac_clear(NULL);

    /* HKDF: the 255 * HashLen bound is exact, and one byte more is refused. */
    memset(buf, 0x5a, sizeof(buf));
    st = aead_hkdf_extract(AEAD_DIGEST_SHA256, NULL, 0u, buf, 32u, prk,
                           sizeof(prk), &len);
    AEAD_CHECK(st == AEAD_OK);
    AEAD_CHECK_EQ_U64(len, 32u);
    /*
     * RFC 5869 caps OKM at 255 * HashLen, which is 8160 bytes for SHA-256.
     * aead_hkdf_expand() has no out_cap parameter -- the caller owns the
     * buffer -- so this check needs a buffer at least that large.  Using the
     * shared `buf` (BIG = 4096) overflowed the stack.
     */
    {
        static uint8_t max_okm[255u * 32u];

        AEAD_CHECK(aead_hkdf_expand(AEAD_DIGEST_SHA256, prk, 32u, NULL, 0u,
                                    max_okm, 255u * 32u) == AEAD_OK);
    }
    AEAD_CHECK(aead_hkdf_expand(AEAD_DIGEST_SHA256, prk, 32u, NULL, 0u, buf,
                                255u * 32u + 1u) == AEAD_ERR_LENGTH_LIMIT);
    AEAD_CHECK(aead_hkdf_expand(AEAD_DIGEST_SHA256, prk, 32u, NULL, 0u, NULL,
                                16u) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_hkdf_expand(AEAD_DIGEST_SHA256, NULL, 32u, NULL, 0u, buf,
                                16u) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_hkdf_expand(AEAD_DIGEST_SHA256, prk, 0u, NULL, 0u, buf,
                                16u) == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_hkdf_expand(AEAD_DIGEST_SHAKE128, prk, 32u, NULL, 0u, buf,
                                16u) == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_hkdf_expand(AEAD_DIGEST_SHA256, prk, 32u, NULL, 0u, buf,
                                0u) == AEAD_OK);
    AEAD_CHECK(aead_hkdf_extract(AEAD_DIGEST_SHA256, NULL, 0u, NULL, 0u, NULL,
                                 sizeof(prk), &len) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_hkdf_extract(AEAD_DIGEST_SHA256, NULL, 0u, buf, 32u, prk,
                                 31u, &len) == AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK(aead_hkdf(AEAD_DIGEST_SHA256, NULL, 0u, buf, 32u, NULL, 0u,
                         NULL, 16u) == AEAD_ERR_NULL_PTR);

    /* TLS 1.2 PRF: NULL label, over-long label, NULL output. */
    AEAD_CHECK(aead_tls12_prf(AEAD_DIGEST_SHA256, buf, 32u, NULL, NULL, 0u,
                              buf, 16u) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_tls12_prf(AEAD_DIGEST_SHA256, NULL, 32u, "x", NULL, 0u,
                              buf, 16u) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_tls12_prf(AEAD_DIGEST_SHA256, buf, 32u, "x", NULL, 0u,
                              NULL, 16u) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_tls12_prf(AEAD_DIGEST_SHAKE256, buf, 32u, "x", NULL, 0u,
                              buf, 16u) == AEAD_ERR_INVALID_ARG);
    {
        char long_label[300];

        memset(long_label, 'a', sizeof(long_label) - 1u);
        long_label[sizeof(long_label) - 1u] = '\0';
        AEAD_CHECK(aead_tls12_prf(AEAD_DIGEST_SHA256, buf, 32u, long_label,
                                  NULL, 0u, buf, 16u)
                   == AEAD_ERR_LENGTH_LIMIT);
    }

    /* TLS 1.0 PRF: an empty secret is legal, a NULL non-empty one is not. */
    AEAD_CHECK(aead_tls10_prf(NULL, 0u, "master secret", NULL, 0u, buf, 16u)
               == AEAD_OK);
    AEAD_CHECK(aead_tls10_prf(NULL, 32u, "master secret", NULL, 0u, buf, 16u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_tls10_prf(buf, 32u, NULL, NULL, 0u, buf, 16u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_tls10_prf(buf, 32u, "x", NULL, 0u, NULL, 16u)
               == AEAD_ERR_NULL_PTR);

    /*
     * Split boundaries.  The contract says S1 and S2 are both
     * ceil(secret_len / 2) bytes and an odd secret repeats its middle byte,
     * so the split index is secret_len - half.  Lengths 1 and 3 are the cases
     * where that arithmetic is easiest to get wrong: for 1 both halves cover
     * the same byte, for 3 S2 starts one byte in.  A 32-bit build wraps
     * `secret_len + 1` only near SIZE_MAX, which is unreachable with a real
     * buffer, so these lengths are about the split rule, not about overflow.
     * A zero-length output must be a no-op (documented), not an error.
     */
    {
        static const uint8_t one[1] = { 0x01u };
        static const uint8_t three[3] = { 0x01u, 0x02u, 0x03u };
        static const uint8_t seed4[4] = { 0x02u, 0x02u, 0x02u, 0x02u };

        AEAD_CHECK(aead_tls10_prf(one, 1u, "test", seed4, sizeof(seed4),
                                  buf, 16u) == AEAD_OK);
        AEAD_CHECK(aead_tls10_prf(three, 3u, "test", seed4, sizeof(seed4),
                                  buf, 16u) == AEAD_OK);
        AEAD_CHECK(aead_tls10_prf(one, 1u, "test", seed4, sizeof(seed4),
                                  buf, 0u) == AEAD_OK);
    }

    /* TLS 1.3 Expand-Label: label 1..249, context <= 255, output <= 65535. */
    AEAD_CHECK(aead_tls13_hkdf_expand_label(AEAD_DIGEST_SHA256, buf, 32u, "",
                                            NULL, 0u, buf, 16u)
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_tls13_hkdf_expand_label(AEAD_DIGEST_SHA256, buf, 32u, NULL,
                                            NULL, 0u, buf, 16u)
               == AEAD_ERR_NULL_PTR);
    {
        char long_label[300];

        memset(long_label, 'a', 250u);
        long_label[250u] = '\0';
        AEAD_CHECK(aead_tls13_hkdf_expand_label(AEAD_DIGEST_SHA256, buf, 32u,
                                                long_label, NULL, 0u, buf, 16u)
                   == AEAD_ERR_LENGTH_LIMIT);
        /* 249 bytes of label is the last legal length. */
        memset(long_label, 'a', 249u);
        long_label[249u] = '\0';
        AEAD_CHECK(aead_tls13_hkdf_expand_label(AEAD_DIGEST_SHA256, buf, 32u,
                                                long_label, NULL, 0u, buf, 16u)
                   == AEAD_OK);
    }
    AEAD_CHECK(aead_tls13_hkdf_expand_label(AEAD_DIGEST_SHA256, buf, 32u, "key",
                                            buf, 256u, buf, 16u)
               == AEAD_ERR_LENGTH_LIMIT);
    AEAD_CHECK(aead_tls13_hkdf_expand_label(AEAD_DIGEST_SHA256, buf, 32u, "key",
                                            NULL, 0u, buf, 65536u)
               == AEAD_ERR_LENGTH_LIMIT);
    AEAD_CHECK(aead_tls13_hkdf_expand_label(AEAD_DIGEST_SHA256, buf, 32u, "key",
                                            NULL, 0u, NULL, 16u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_tls13_hkdf_expand_label(AEAD_DIGEST_SHA256, NULL, 32u, "key",
                                            NULL, 0u, buf, 16u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_tls13_hkdf_expand_label(AEAD_DIGEST_SHA256, buf, 0u, "key",
                                            NULL, 0u, buf, 16u)
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_tls13_hkdf_expand_label(AEAD_DIGEST_SHAKE128, buf, 32u,
                                            "key", NULL, 0u, buf, 16u)
               == AEAD_ERR_INVALID_ARG);

    AEAD_CHECK(aead_tls13_derive_secret(AEAD_DIGEST_SHA256, buf, 32u, "x",
                                        buf, 64u, buf, 32u)
               == AEAD_ERR_LENGTH_LIMIT);
    AEAD_CHECK(aead_tls13_derive_secret(AEAD_DIGEST_SHA256, buf, 32u, "x",
                                        NULL, 4u, buf, 32u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_tls13_early_secret(AEAD_DIGEST_SHA256, NULL, 0u, NULL)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_tls13_early_secret(AEAD_DIGEST_SHAKE128, NULL, 0u, buf)
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_tls13_handshake_secret(AEAD_DIGEST_SHA256, NULL, buf, 32u,
                                           buf) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_tls13_handshake_secret(AEAD_DIGEST_SHA256, buf, NULL, 32u,
                                           buf) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_tls13_master_secret(AEAD_DIGEST_SHA256, NULL, buf)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_tls13_traffic_keys(AEAD_DIGEST_SHA256, buf, NULL,
                                       NULL, 16u, buf, 12u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_tls13_traffic_keys(AEAD_DIGEST_SHA256, buf, NULL,
                                       buf, 16u, NULL, 12u)
               == AEAD_ERR_NULL_PTR);

    /* Schedule ordering: no stage may be skipped or re-entered. */
    {
        aead_tls13_key_schedule sched;

        AEAD_CHECK(aead_tls13_schedule_init(NULL, AEAD_DIGEST_SHA256, NULL, 0u)
                   == AEAD_ERR_NULL_PTR);
        AEAD_CHECK(aead_tls13_schedule_init(&sched, AEAD_DIGEST_SHAKE128, NULL,
                                            0u) == AEAD_ERR_INVALID_ARG);
        AEAD_CHECK(aead_tls13_schedule_init(&sched, AEAD_DIGEST_SHA256, NULL,
                                            0u) == AEAD_OK);
        AEAD_CHECK(aead_tls13_schedule_master(&sched) == AEAD_ERR_STATE);
        AEAD_CHECK(aead_tls13_schedule_secret(&sched, AEAD_TLS13_STAGE_MASTER,
                                              buf, 64u, &len)
                   == AEAD_ERR_STATE);
        AEAD_CHECK(aead_tls13_schedule_secret(&sched, AEAD_TLS13_STAGE_EARLY,
                                              buf, 31u, &len)
                   == AEAD_ERR_BUFFER_TOO_SMALL);
        AEAD_CHECK(aead_tls13_schedule_secret(&sched, AEAD_TLS13_STAGE_EARLY,
                                              buf, 64u, &len) == AEAD_OK);
        AEAD_CHECK_EQ_U64(len, 32u);
        AEAD_CHECK(aead_tls13_schedule_secret(NULL, AEAD_TLS13_STAGE_EARLY, buf,
                                              64u, &len) == AEAD_ERR_NULL_PTR);
        AEAD_CHECK(aead_tls13_schedule_secret(&sched, AEAD_TLS13_STAGE_EARLY,
                                              NULL, 64u, &len)
                   == AEAD_ERR_NULL_PTR);
        AEAD_CHECK(aead_tls13_schedule_handshake(&sched, NULL, 32u)
                   == AEAD_ERR_NULL_PTR);
        AEAD_CHECK(aead_tls13_schedule_handshake(&sched, buf, 32u) == AEAD_OK);
        AEAD_CHECK(aead_tls13_schedule_handshake(&sched, buf, 32u)
                   == AEAD_ERR_STATE);
        AEAD_CHECK(aead_tls13_schedule_master(&sched) == AEAD_OK);
        AEAD_CHECK(aead_tls13_schedule_master(&sched) == AEAD_ERR_STATE);
        aead_tls13_schedule_clear(&sched);
        aead_tls13_schedule_clear(NULL);
        AEAD_CHECK(aead_tls13_schedule_secret(&sched, AEAD_TLS13_STAGE_EARLY,
                                              buf, 64u, &len)
                   == AEAD_ERR_CTX_CORRUPT);
    }
}

/* The generic layer must agree with the frozen SHA-256 fast path. */
AEAD_TEST(kdf_sha256_parity)
{
    uint8_t key[80];
    uint8_t data[200];
    uint8_t a[32];
    uint8_t b[64];
    uint8_t prk_a[32];
    uint8_t prk_b[64];
    uint8_t okm_a[100];
    uint8_t okm_b[100];
    size_t len = 0u;
    size_t i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 13u + 5u);
    }
    for (i = 0u; i < sizeof(data); i++) {
        data[i] = (uint8_t)(i * 31u + 7u);
    }

    AEAD_CHECK(aead_hmac_sha256(key, sizeof(key), data, sizeof(data), a)
               == AEAD_OK);
    AEAD_CHECK(aead_hmac(AEAD_DIGEST_SHA256, key, sizeof(key), data,
                         sizeof(data), b, sizeof(b), &len) == AEAD_OK);
    AEAD_CHECK_EQ_U64(len, 32u);
    AEAD_CHECK_EQ_MEM(a, b, 32u);

    AEAD_CHECK(aead_hkdf_sha256_extract(data, 13u, key, sizeof(key), prk_a)
               == AEAD_OK);
    AEAD_CHECK(aead_hkdf_extract(AEAD_DIGEST_SHA256, data, 13u, key,
                                 sizeof(key), prk_b, sizeof(prk_b), &len)
               == AEAD_OK);
    AEAD_CHECK_EQ_U64(len, 32u);
    AEAD_CHECK_EQ_MEM(prk_a, prk_b, 32u);

    AEAD_CHECK(aead_hkdf_sha256_expand(prk_a, data, 17u, okm_a, sizeof(okm_a))
               == AEAD_OK);
    AEAD_CHECK(aead_hkdf_expand(AEAD_DIGEST_SHA256, prk_b, 32u, data, 17u,
                                okm_b, sizeof(okm_b)) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(okm_a, okm_b, sizeof(okm_a));
}

