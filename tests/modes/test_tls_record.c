/*
 * test_tls_record.c -- TLS cipher-suite registry and record-layer vectors.
 *
 * Two independent halves, each with its own oracle:
 *
 *   Registry   The table is generated from the IANA registry CSV.  The tests
 *              here check the INVARIANTS that a bad regeneration would break
 *              (sorted, unique, no NULL names, every row classified, lookup
 *              agrees with the scan) plus a handful of spot values that are
 *              quoted from the defining RFCs, so a generator bug that keeps
 *              the table sorted is still caught.
 *
 *   Records    Expected bytes were produced by .opencode/tmp/tls/ref_records.py,
 *              an independent implementation written from RFC 9846 s.5.2-5.4,
 *              RFC 5288 s.3, RFC 7905 s.2, RFC 5246 s.6.2.3 and RFC 6101
 *              s.5.2.3.2 using only hashlib/hmac and the `cryptography`
 *              package's AESGCM/ChaCha20Poly1305/Cipher primitives.  It never
 *              calls this library, so agreement means the library matches an
 *              outside oracle rather than matching itself.
 */
#include "hexio.h"
#include "runner.h"

#include <aead/aead_tls.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Registry invariants                                                 */
/* ------------------------------------------------------------------ */

AEAD_TEST(tls_registry_shape)
{
    size_t n = aead_tls_suite_count();
    size_t i;

    AEAD_CHECK(n > 300u);            /* IANA has >350 concrete suites   */
    AEAD_CHECK(aead_tls_suite_at(n) == NULL);
    AEAD_CHECK(aead_tls_suite_at(n + 100u) == NULL);
    AEAD_CHECK(aead_tls_suite_find(0xFFFFu) == NULL);

    for (i = 0u; i < n; i++) {
        const aead_tls_suite_info *s = aead_tls_suite_at(i);

        AEAD_CHECK(s != NULL);
        if (s == NULL) {
            continue;
        }
        AEAD_CHECK(s->name != NULL);
        AEAD_CHECK(s->name[0] == 'T');
        /*
         * kex/mac may legitimately be NONE: SCSV signalling values and the
         * RFC 9150 integrity-only suites have no key exchange, and TLS 1.3
         * suites carry no record MAC (the hash feeds HKDF instead).  What must
         * never happen is a value outside the enum.
         */
        AEAD_CHECK(s->kex >= AEAD_TLS_KEX_NONE && s->kex < AEAD_TLS_KEX_COUNT);
        AEAD_CHECK(s->cipher > AEAD_TLS_CIPHER_NONE
                   && s->cipher < AEAD_TLS_CIPHER_COUNT);
        AEAD_CHECK(s->mac >= AEAD_TLS_MAC_NONE && s->mac < AEAD_TLS_MAC_COUNT);
        AEAD_CHECK(s->is_aead <= 1u);
        AEAD_CHECK(s->is_tls13 <= 1u);

        /*
         * A negotiable (non-SCSV) suite must name a cipher.  The one exception
         * that IANA really registers is TLS_NULL_WITH_NULL_NULL (0x0000),
         * which is the "no protection" placeholder and is deprecated by
         * policy rather than absent from the registry.
         */
        if (!aead_tls_suite_is_scsv(s) && s->id != 0x0000u) {
            AEAD_CHECK(s->cipher != AEAD_TLS_CIPHER_NONE);
            AEAD_CHECK(s->cipher != AEAD_TLS_CIPHER_NULL_NULL);
        }

        /* Strictly ascending ids: the binary search depends on it. */
        if (i > 0u) {
            AEAD_CHECK(aead_tls_suite_at(i - 1u)->id < s->id);
        }
        /* find() must agree with the scan for every row. */
        AEAD_CHECK(aead_tls_suite_find(s->id) == s);
    }
}

AEAD_TEST(tls_registry_spot_values)
{
    /* Values quoted from the defining documents, not from the generator. */
    const aead_tls_suite_info *s;

    s = aead_tls_suite_find(0x1301u);     /* RFC 9846 Table 5 */
    AEAD_CHECK(s != NULL);
    if (s != NULL) {
        AEAD_CHECK(strcmp(s->name, "TLS_AES_128_GCM_SHA256") == 0);
        AEAD_CHECK(s->is_tls13 == 1u);
        AEAD_CHECK(s->is_aead == 1u);
        AEAD_CHECK(s->key_len == 16u);
        AEAD_CHECK(s->tag_len == 16u);
        AEAD_CHECK(s->fixed_iv_len == 12u);
        AEAD_CHECK(s->explicit_len == 0u);
    }

    s = aead_tls_suite_find(0x1303u);     /* TLS_CHACHA20_POLY1305_SHA256 */
    AEAD_CHECK(s != NULL);
    if (s != NULL) {
        AEAD_CHECK(s->key_len == 32u);
        AEAD_CHECK(s->tag_len == 16u);
        AEAD_CHECK(s->fixed_iv_len == 12u);
    }

    s = aead_tls_suite_find(0xC02Fu);     /* RFC 5289 ECDHE_RSA_AES128_GCM */
    AEAD_CHECK(s != NULL);
    if (s != NULL) {
        AEAD_CHECK(s->is_tls13 == 0u);
        AEAD_CHECK(s->is_aead == 1u);
        AEAD_CHECK(s->key_len == 16u);
        AEAD_CHECK(s->fixed_iv_len == 4u);    /* RFC 5288 s.3 salt     */
        AEAD_CHECK(s->explicit_len == 8u);    /* RFC 5288 s.3 nonce    */
        AEAD_CHECK(s->kex == AEAD_TLS_KEX_ECDHE_RSA);
        AEAD_CHECK(s->mac == AEAD_TLS_MAC_SHA256);
    }

    s = aead_tls_suite_find(0xCCA8u);     /* RFC 7905 ChaCha20-Poly1305 */
    AEAD_CHECK(s != NULL);
    if (s != NULL) {
        AEAD_CHECK(s->is_aead == 1u);
        AEAD_CHECK(s->key_len == 32u);
        AEAD_CHECK(s->fixed_iv_len == 4u);
        AEAD_CHECK(s->explicit_len == 8u);
    }

    s = aead_tls_suite_find(0x002Fu);     /* RFC 5246 AES128-CBC-SHA */
    AEAD_CHECK(s != NULL);
    if (s != NULL) {
        AEAD_CHECK(s->is_aead == 0u);
        AEAD_CHECK(s->key_len == 16u);
        AEAD_CHECK(s->block_len == 16u);
        AEAD_CHECK(s->tag_len == 20u);    /* HMAC-SHA1 output */
        AEAD_CHECK(s->mac == AEAD_TLS_MAC_SHA);
    }

    s = aead_tls_suite_find(0x000Au);     /* RFC 5246 3DES-EDE-CBC-SHA */
    AEAD_CHECK(s != NULL);
    if (s != NULL) {
        AEAD_CHECK(s->key_len == 24u);
        AEAD_CHECK(s->block_len == 8u);
        AEAD_CHECK(s->tag_len == 20u);
    }

    s = aead_tls_suite_find(0x00C6u);     /* RFC 8998 TLS_SM4_GCM_SM3 */
    AEAD_CHECK(s != NULL);
    if (s != NULL) {
        AEAD_CHECK(s->is_tls13 == 1u);
        AEAD_CHECK(s->key_len == 16u);
        AEAD_CHECK(s->mac == AEAD_TLS_MAC_SM3);
    }

    s = aead_tls_suite_find(0x00FFu);     /* RFC 5746 SCSV */
    AEAD_CHECK(s != NULL);
    if (s != NULL) {
        AEAD_CHECK(aead_tls_suite_is_scsv(s) == 1);
    }
    s = aead_tls_suite_find(0x5600u);     /* RFC 7507 FALLBACK_SCSV */
    AEAD_CHECK(s != NULL);
    if (s != NULL) {
        AEAD_CHECK(aead_tls_suite_is_scsv(s) == 1);
    }
}

AEAD_TEST(tls_registry_status_policy)
{
    const aead_tls_suite_info *s;
    const char *why = NULL;

    /* RFC 7465: RC4 MUST NOT be used. */
    s = aead_tls_suite_find(0x0005u);     /* TLS_RSA_WITH_RC4_128_SHA */
    AEAD_CHECK(s != NULL);
    AEAD_CHECK(aead_tls_suite_status(s, &why) == AEAD_TLS_STATUS_DEPRECATED);
    AEAD_CHECK(why != NULL && strstr(why, "7465") != NULL);

    /* RFC 10015 s.3: TLS 1.2 static RSA kex MUST NOT be offered. */
    s = aead_tls_suite_find(0x002Fu);
    AEAD_CHECK(s != NULL);
    AEAD_CHECK(aead_tls_suite_status(s, &why) == AEAD_TLS_STATUS_DEPRECATED);
    AEAD_CHECK(why != NULL && strstr(why, "10015") != NULL);

    /* RFC 10015 s.2: non-ephemeral FFDH MUST NOT be offered. */
    s = aead_tls_suite_find(0x0030u);     /* TLS_DH_DSS_WITH_AES_128_CBC_SHA */
    AEAD_CHECK(s != NULL);
    AEAD_CHECK(aead_tls_suite_status(s, &why) == AEAD_TLS_STATUS_DEPRECATED);
    AEAD_CHECK(why != NULL && strstr(why, "10015") != NULL);

    /* RFC 10015 s.4: static ECDH is discouraged, not forbidden. */
    s = aead_tls_suite_find(0xC004u);     /* TLS_ECDH_ECDSA_AES128_CBC_SHA */
    AEAD_CHECK(s != NULL);
    AEAD_CHECK(aead_tls_suite_status(s, &why) == AEAD_TLS_STATUS_DISCOURAGED);

    /* A currently-fine ECDHE+AEAD suite keeps status OK. */
    s = aead_tls_suite_find(0xC02Fu);
    AEAD_CHECK(s != NULL);
    AEAD_CHECK(aead_tls_suite_status(s, &why) == AEAD_TLS_STATUS_OK);

    /* TLS 1.3 suites are OK. */
    s = aead_tls_suite_find(0x1301u);
    AEAD_CHECK(s != NULL);
    AEAD_CHECK(aead_tls_suite_status(s, &why) == AEAD_TLS_STATUS_OK);

    /* SCSV is a signalling value, not a cipher. */
    s = aead_tls_suite_find(0x00FFu);
    AEAD_CHECK(s != NULL);
    AEAD_CHECK(aead_tls_suite_status(s, &why) == AEAD_TLS_STATUS_NOT_A_CIPHER);

    /* NULL encryption is deprecated. */
    s = aead_tls_suite_find(0x0002u);     /* TLS_RSA_WITH_NULL_SHA */
    AEAD_CHECK(s != NULL);
    AEAD_CHECK(aead_tls_suite_status(s, &why) == AEAD_TLS_STATUS_DEPRECATED);

    /* NULL safety. */
    AEAD_CHECK(aead_tls_suite_status(NULL, &why) == AEAD_TLS_STATUS_UNASSIGNED);
    AEAD_CHECK(aead_tls_suite_status(NULL, NULL) == AEAD_TLS_STATUS_UNASSIGNED);
}

AEAD_TEST(tls_registry_tctp_profile)
{
    size_t n = aead_tls_suite_count();
    size_t i;
    size_t ok = 0u;

    for (i = 0u; i < n; i++) {
        const aead_tls_suite_info *s = aead_tls_suite_at(i);

        if (s == NULL || !aead_tls_suite_meets_tctp_profile(s)) {
            continue;
        }
        ok++;
        /* Everything that passes the profile must be AEAD and, for 1.2, use
         * ECDHE.  Asserting the consequence here means a future classifier
         * change cannot quietly admit CBC or static RSA. */
        AEAD_CHECK(s->is_aead == 1u);
        if (!s->is_tls13) {
            AEAD_CHECK(s->kex == AEAD_TLS_KEX_ECDHE_ECDSA
                       || s->kex == AEAD_TLS_KEX_ECDHE_RSA
                       || s->kex == AEAD_TLS_KEX_ECDHE_PSK);
        }
        AEAD_CHECK(s->mac != AEAD_TLS_MAC_MD5);
        AEAD_CHECK(s->mac != AEAD_TLS_MAC_SHA);
    }

    /* The profile must be satisfiable: if this fails, the tctp project's hard
     * constraint cannot be met by this library at all. */
    AEAD_CHECK(ok >= 4u);

    /* Specifically: the canonical TLS 1.2 suites the spec names must qualify. */
    {
        const aead_tls_suite_info *s;

        s = aead_tls_suite_find(0xC02Fu);   /* ECDHE_RSA_AES128_GCM_SHA256 */
        AEAD_CHECK(s != NULL && aead_tls_suite_meets_tctp_profile(s));
        s = aead_tls_suite_find(0xC030u);   /* ECDHE_RSA_AES256_GCM_SHA384 */
        AEAD_CHECK(s != NULL && aead_tls_suite_meets_tctp_profile(s));
        s = aead_tls_suite_find(0xC02Bu);   /* ECDHE_ECDSA_AES128_GCM_SHA256 */
        AEAD_CHECK(s != NULL && aead_tls_suite_meets_tctp_profile(s));
        s = aead_tls_suite_find(0xCCA8u);   /* ECDHE_RSA_CHACHA20_POLY1305 */
        AEAD_CHECK(s != NULL && aead_tls_suite_meets_tctp_profile(s));
        s = aead_tls_suite_find(0x1301u);   /* TLS_AES_128_GCM_SHA256 */
        AEAD_CHECK(s != NULL && aead_tls_suite_meets_tctp_profile(s));

        /* And the forbidden ones must not. */
        s = aead_tls_suite_find(0x002Fu);   /* AES128-CBC-SHA: CBC */
        AEAD_CHECK(s != NULL && !aead_tls_suite_meets_tctp_profile(s));
        s = aead_tls_suite_find(0x0005u);   /* RC4 */
        AEAD_CHECK(s != NULL && !aead_tls_suite_meets_tctp_profile(s));
        s = aead_tls_suite_find(0x000Au);   /* 3DES */
        AEAD_CHECK(s != NULL && !aead_tls_suite_meets_tctp_profile(s));
        s = aead_tls_suite_find(0x009Cu);   /* RSA kex + GCM: no ECDHE */
        AEAD_CHECK(s != NULL && !aead_tls_suite_meets_tctp_profile(s));
    }
}

/* ------------------------------------------------------------------ */
/* Record vectors                                                      */
/* ------------------------------------------------------------------ */

typedef struct rec_vec {
    const char *name;
    const char *hex;
    size_t      len;
} rec_vec;

/* Generated by .opencode/tmp/tls/ref_records.py (independent oracle). */
static const rec_vec tls13_vectors[] = {
    { "tls13_aes128gcm_seq0_empty",
      "d317a74b56ec4e2d4332b30c21375082cc", 17u },
    { "tls13_aes128gcm_seq0_hello",
      "ac4b6fc3606fc18065b139d4e63107d2983793dffe04477974325b1c1f6f", 30u },
    { "tls13_aes128gcm_seq5_hello",
      "72ea40f825152ee1ca737f5d57267a4d1022222590535d8d1f30ff4509f1", 30u },
    { "tls13_aes128gcm_seq1_pad8",
      "41bb1038a30a27a58a9d125413ca58d43ae5febca5ae9850ad4062e9", 28u },
    { "tls13_chacha_seq3",
      "2822ee9422c2ae84fd5fc0a07b1ea92aedec5456", 20u },
};

static const rec_vec tls12_aead_vectors[] = {
    { "tls12_aes128gcm_seq0_empty",
      "000000000000000067df0ec20754934ab38013bc6d6a8233", 24u },
    { "tls12_aes128gcm_seq0_hello",
      "00000000000000008cfcd2aa76a8415628d5f02e08cc5d537eed416d13af6c3ea93b5bc348", 37u },
    { "tls12_aes128gcm_seq7_hello",
      "000000000000000760d905cbd0cb870bac55aae28590b5a00a5382bae93cfaccb8b588b9a5", 37u },
    { "tls12_chacha_seq0_hello",
      "000000000000000045a5e80f275dab8a6839a5ec73eae3c72506c7f1ab2f001bac44e4dffd", 37u },
};

static const rec_vec tls12_cbc_vectors[] = {
    { "tls12_aescbc_sha1_seq0_hello",
      "606162636465666768696a6b6c6d6e6f8d44bff8a720e311c37e3e0dc2b8d0052615f7bf4ae9060dfedc60a787c23474d5c7abc8960efa2569c7fe2c575813af", 64u },
    { "tls12_aescbc_sha1_seq0_exact16",
      "606162636465666768696a6b6c6d6e6f84739a8228c544d3fc229550a8187f666700843eeb83a80626e09a98733b0cc97d349ca1c0e5290330fe8cc31e012e40", 64u },
    { "tls12_aescbc_sha1_seq0_empty",
      "606162636465666768696a6b6c6d6e6f1c15ac3497d77246c27f11b640a5aa41f6fe152a496d74711bc3892949f9e44f", 48u },
    { "tls12_aescbc_sha256_seq2",
      "606162636465666768696a6b6c6d6e6fbba215a50acdb8594b81f8c06f82d9ce06b21a9e054e0612e9fb92cb41f90a7ac53a9b69d7e9079425aea7126c8565ab", 64u },
};

static const rec_vec ssl3_vectors[] = {
    /* SSL 3.0 has no explicit IV: 48 bytes = 3 ciphertext blocks. */
    { "ssl3_aescbc_sha1_seq0_hello",
      "1ca3df86c347b97ef7f6f8439f801f25683935ca6e175a96a2afd316c139429337ae1ae2ed4653b4013d8ad21009275d", 48u },
};

static const rec_vec tls10_vectors[] = {
    /* TLS 1.0 has no explicit IV either; only the version in the MAC differs. */
    { "tls10_aescbc_sha1_seq0_hello",
      "e4d9be0c0c4851e7ca97d08ab098fce40dd46da030189c2cd50e914eb9b4367dec3ad75ec38981ed3f3a25c57cd5174b", 48u },
};

/*
 * Build the 5-byte record header.
 *
 * TLS 1.2 and earlier: the type byte IS the content type.
 * TLS 1.3: the outer type is ALWAYS application_data (23) and the
 *          legacy_record_version field is fixed at 0x0303, NOT 0x0304
 *          (RFC 9846 s.5.1: "legacy_record_version MUST be set to 0x0303 for
 *          all records other than an initial ClientHello").  Passing 0x0304
 *          here would authenticate a header no real peer ever sends.
 */
static void make_header(uint8_t hdr[5], uint8_t ctype, uint16_t version,
                        uint8_t outer_always_appdata)
{
    uint16_t wire_version = outer_always_appdata ? 0x0303u : version;

    hdr[0] = outer_always_appdata ? 23u : ctype;
    hdr[1] = (uint8_t)(wire_version >> 8);
    hdr[2] = (uint8_t)(wire_version & 0xFFu);
    hdr[3] = 0u;
    hdr[4] = 0u;
}

static void check_vector(const aead_tls_record_ctx *ctx, const rec_vec *v,
                         uint64_t seq, uint8_t ctype, uint16_t version,
                         const uint8_t *pt, size_t pt_len)
{
    uint8_t want[256];
    uint8_t got[256];
    uint8_t back[256];
    uint8_t hdr[5];
    uint8_t got_type = 0u;
    size_t want_len = 0u;
    size_t got_len = 0u;
    size_t back_len = 0u;
    aead_status rc;
    int tls13 = (version == AEAD_TLS_VERSION_TLS1_3) ? 1 : 0;

    make_header(hdr, ctype, version, (uint8_t)tls13);

    AEAD_CHECK(aead_hex_decode(v->hex, want, sizeof(want), &want_len) == 0);
    AEAD_CHECK_MSG(want_len == v->len, v->name);

    memset(got, 0, sizeof(got));
    rc = aead_tls_record_seal(ctx, seq, ctype, hdr, sizeof(hdr), pt, pt_len,
                              got, sizeof(got), &got_len);
    AEAD_CHECK_MSG(rc == AEAD_OK, v->name);
    AEAD_CHECK_MSG(got_len == want_len, v->name);
    AEAD_CHECK_EQ_MEM(got, want, want_len);

    /* Round trip: open() must recover the original fragment and type. */
    memset(back, 0, sizeof(back));
    rc = aead_tls_record_open(ctx, seq, hdr, sizeof(hdr), want, want_len, back,
                              sizeof(back), &back_len, &got_type);
    AEAD_CHECK_MSG(rc == AEAD_OK, v->name);
    AEAD_CHECK_MSG(back_len == pt_len, v->name);
    AEAD_CHECK_MSG(got_type == ctype, v->name);
    AEAD_CHECK_EQ_MEM(back, pt, pt_len);
}

/* Fixed inputs shared by the vector checks. */
static const uint8_t K13_AES[16] = {
    0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,
    0x08,0x09,0x0a,0x0b,0x0c,0x0d,0x0e,0x0f };
static const uint8_t IV13[12] = {
    0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,
    0x18,0x19,0x1a,0x1b };
static const uint8_t K13_CHACHA[32] = {
    0x20,0x21,0x22,0x23,0x24,0x25,0x26,0x27,
    0x28,0x29,0x2a,0x2b,0x2c,0x2d,0x2e,0x2f,
    0x30,0x31,0x32,0x33,0x34,0x35,0x36,0x37,
    0x38,0x39,0x3a,0x3b,0x3c,0x3d,0x3e,0x3f };
static const uint8_t SALT4[4] = { 0x30,0x31,0x32,0x33 };
static const uint8_t K12_AES[16] = {
    0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,
    0x08,0x09,0x0a,0x0b,0x0c,0x0d,0x0e,0x0f };
static const uint8_t K12_CHACHA[32] = {
    0x40,0x41,0x42,0x43,0x44,0x45,0x46,0x47,
    0x48,0x49,0x4a,0x4b,0x4c,0x4d,0x4e,0x4f,
    0x50,0x51,0x52,0x53,0x54,0x55,0x56,0x57,
    0x58,0x59,0x5a,0x5b,0x5c,0x5d,0x5e,0x5f };
static const uint8_t K_CBC[16] = {
    0x50,0x51,0x52,0x53,0x54,0x55,0x56,0x57,
    0x58,0x59,0x5a,0x5b,0x5c,0x5d,0x5e,0x5f };
static const uint8_t IV_CBC[16] = {
    0x60,0x61,0x62,0x63,0x64,0x65,0x66,0x67,
    0x68,0x69,0x6a,0x6b,0x6c,0x6d,0x6e,0x6f };
static const uint8_t MK_SHA1[20] = {
    0x70,0x71,0x72,0x73,0x74,0x75,0x76,0x77,
    0x78,0x79,0x7a,0x7b,0x7c,0x7d,0x7e,0x7f,
    0x80,0x81,0x82,0x83 };
static const uint8_t MK_SHA256[32] = {
    0x80,0x81,0x82,0x83,0x84,0x85,0x86,0x87,
    0x88,0x89,0x8a,0x8b,0x8c,0x8d,0x8e,0x8f,
    0x90,0x91,0x92,0x93,0x94,0x95,0x96,0x97,
    0x98,0x99,0x9a,0x9b,0x9c,0x9d,0x9e,0x9f };


AEAD_TEST(tls_record_tls13)
{
    aead_tls_record_ctx ctx;
    aead_tls_record_keys keys;
    const aead_tls_suite_info *s;
    const uint8_t hello[13] = { 'h','e','l','l','o',' ','w','o','r','l','d','!','!' };
    const uint8_t xyz[3] = { 'x','y','z' };
    const uint8_t abc[3] = { 'a','b','c' };

    /* TLS_AES_128_GCM_SHA256 */
    s = aead_tls_suite_find(0x1301u);
    AEAD_CHECK(s != NULL);
    if (s == NULL) {
        return;
    }
    keys.key = K13_AES;       keys.key_len = 16u;
    keys.iv = IV13;           keys.iv_len = 12u;
    keys.mac_key = NULL;      keys.mac_key_len = 0u;

    AEAD_CHECK(aead_tls_record_init(&ctx, AEAD_TLS_VERSION_TLS1_3, s, &keys, 0u)
               == AEAD_OK);

    check_vector(&ctx, &tls13_vectors[0], 0u, 23u, AEAD_TLS_VERSION_TLS1_3, hello, 0u);
    check_vector(&ctx, &tls13_vectors[1], 0u, 22u, AEAD_TLS_VERSION_TLS1_3, hello, 13u);
    check_vector(&ctx, &tls13_vectors[2], 5u, 22u, AEAD_TLS_VERSION_TLS1_3, hello, 13u);
    /* The pad8 vector has 8 padding bytes; seal() emits pad_len 0, so its
     * bytes cannot match.  Verify instead that a padded record from the oracle
     * still OPENS correctly, which is the property that matters for a peer
     * that pads. */
    {
        uint8_t body[256];
        uint8_t back[256];
        uint8_t hdr[5];
        uint8_t got_type = 0u;
        size_t body_len = 0u;
        size_t back_len = 0u;

        AEAD_CHECK(aead_hex_decode(tls13_vectors[3].hex, body, sizeof(body),
                                   &body_len) == 0);
        AEAD_CHECK(body_len == tls13_vectors[3].len);
        /* TLS 1.3 outer type is always application_data. */
        make_header(hdr, 23u, AEAD_TLS_VERSION_TLS1_3, 1u);
        AEAD_CHECK(aead_tls_record_open(&ctx, 1u, hdr, sizeof(hdr), body,
                                        body_len, back, sizeof(back),
                                        &back_len, &got_type) == AEAD_OK);
        AEAD_CHECK(back_len == 3u);
        AEAD_CHECK(got_type == 23u);
        AEAD_CHECK_EQ_MEM(back, abc, 3u);
    }

    aead_tls_record_clear(&ctx);

    /* TLS_CHACHA20_POLY1305_SHA256 */
    s = aead_tls_suite_find(0x1303u);
    AEAD_CHECK(s != NULL);
    if (s == NULL) {
        return;
    }
    keys.key = K13_CHACHA;    keys.key_len = 32u;
    keys.iv = IV13;           keys.iv_len = 12u;
    AEAD_CHECK(aead_tls_record_init(&ctx, AEAD_TLS_VERSION_TLS1_3, s, &keys, 0u)
               == AEAD_OK);
    check_vector(&ctx, &tls13_vectors[4], 3u, 23u, AEAD_TLS_VERSION_TLS1_3, xyz, 3u);
    aead_tls_record_clear(&ctx);
}

AEAD_TEST(tls_record_tls12_aead)
{
    aead_tls_record_ctx ctx;
    aead_tls_record_keys keys;
    const aead_tls_suite_info *s;
    const uint8_t hello[13] = { 'h','e','l','l','o',' ','w','o','r','l','d','!','!' };

    s = aead_tls_suite_find(0xC02Fu);   /* ECDHE_RSA_AES128_GCM_SHA256 */
    AEAD_CHECK(s != NULL);
    if (s == NULL) {
        return;
    }
    keys.key = K12_AES;      keys.key_len = 16u;
    keys.iv = SALT4;         keys.iv_len = 4u;
    keys.mac_key = NULL;     keys.mac_key_len = 0u;

    AEAD_CHECK(aead_tls_record_init(&ctx, AEAD_TLS_VERSION_TLS1_2, s, &keys, 0u)
               == AEAD_OK);

    check_vector(&ctx, &tls12_aead_vectors[0], 0u, 23u, AEAD_TLS_VERSION_TLS1_2, hello, 0u);
    check_vector(&ctx, &tls12_aead_vectors[1], 0u, 23u, AEAD_TLS_VERSION_TLS1_2, hello, 13u);
    check_vector(&ctx, &tls12_aead_vectors[2], 7u, 22u, AEAD_TLS_VERSION_TLS1_2, hello, 13u);

    aead_tls_record_clear(&ctx);

    /*
     * TLS_ECDHE_RSA_WITH_CHACHA20_POLY1305_SHA256 (0xCCA8).  Same nonce layout
     * as GCM (RFC 7905 s.2: 4-byte salt || 8-byte explicit nonce), so the
     * vector exercises the ChaCha20 branch of the TLS 1.2 AEAD path.
     */
    s = aead_tls_suite_find(0xCCA8u);
    AEAD_CHECK(s != NULL);
    if (s != NULL) {
        keys.key = K12_CHACHA;  keys.key_len = 32u;
        keys.iv = SALT4;        keys.iv_len = 4u;
        keys.mac_key = NULL;    keys.mac_key_len = 0u;

        AEAD_CHECK(aead_tls_record_init(&ctx, AEAD_TLS_VERSION_TLS1_2, s, &keys,
                                        0u) == AEAD_OK);
        check_vector(&ctx, &tls12_aead_vectors[3], 0u, 23u,
                     AEAD_TLS_VERSION_TLS1_2, hello, 13u);
        aead_tls_record_clear(&ctx);
    }
}

AEAD_TEST(tls_record_cbc_hmac)
{
    aead_tls_record_ctx ctx;
    aead_tls_record_keys keys;
    const aead_tls_suite_info *s;
    const uint8_t hello[13] = { 'h','e','l','l','o',' ','w','o','r','l','d','!','!' };
    const uint8_t exact[16] = { '0','1','2','3','4','5','6','7',
                                '8','9','a','b','c','d','e','f' };

    /* TLS_RSA_WITH_AES_128_CBC_SHA (0x002F): CBC + HMAC-SHA1 */
    s = aead_tls_suite_find(0x002Fu);
    AEAD_CHECK(s != NULL);
    if (s == NULL) {
        return;
    }
    keys.key = K_CBC;        keys.key_len = 16u;
    keys.iv = IV_CBC;        keys.iv_len = 16u;
    keys.mac_key = MK_SHA1;  keys.mac_key_len = 20u;

    AEAD_CHECK(aead_tls_record_init(&ctx, AEAD_TLS_VERSION_TLS1_2, s, &keys, 0u)
               == AEAD_OK);

    check_vector(&ctx, &tls12_cbc_vectors[0], 0u, 23u, AEAD_TLS_VERSION_TLS1_2, hello, 13u);
    check_vector(&ctx, &tls12_cbc_vectors[1], 0u, 23u, AEAD_TLS_VERSION_TLS1_2, exact, 16u);
    check_vector(&ctx, &tls12_cbc_vectors[2], 0u, 23u, AEAD_TLS_VERSION_TLS1_2, hello, 0u);

    aead_tls_record_clear(&ctx);

    /* TLS_RSA_WITH_AES_256_CBC_SHA256 is 0x003D with a 32-byte key; the
     * oracle used a SHA-256 MAC over an AES-128 key, so re-init with the
     * SHA-256 MAC suite that matches the 16-byte key: 0x003C. */
    s = aead_tls_suite_find(0x003Cu);   /* TLS_RSA_WITH_AES_128_CBC_SHA256 */
    AEAD_CHECK(s != NULL);
    if (s == NULL) {
        return;
    }
    keys.key = K_CBC;        keys.key_len = 16u;
    keys.iv = IV_CBC;        keys.iv_len = 16u;
    keys.mac_key = MK_SHA256; keys.mac_key_len = 32u;

    AEAD_CHECK(aead_tls_record_init(&ctx, AEAD_TLS_VERSION_TLS1_2, s, &keys, 0u)
               == AEAD_OK);
    check_vector(&ctx, &tls12_cbc_vectors[3], 2u, 23u, AEAD_TLS_VERSION_TLS1_2, hello, 13u);
    aead_tls_record_clear(&ctx);
}

AEAD_TEST(tls_record_ssl3)
{
    aead_tls_record_ctx ctx;
    aead_tls_record_keys keys;
    const aead_tls_suite_info *s;
    const uint8_t hello[13] = { 'h','e','l','l','o',' ','w','o','r','l','d','!','!' };
        
    s = aead_tls_suite_find(0x002Fu);
    AEAD_CHECK(s != NULL);
    if (s == NULL) {
        return;
    }
    keys.key = K_CBC;        keys.key_len = 16u;
    keys.iv = IV_CBC;        keys.iv_len = 16u;
    keys.mac_key = MK_SHA1;  keys.mac_key_len = 20u;

    AEAD_CHECK(aead_tls_record_init(&ctx, AEAD_TLS_VERSION_SSL3_0, s, &keys, 0u)
               == AEAD_OK);
    check_vector(&ctx, &ssl3_vectors[0], 0u, 23u, AEAD_TLS_VERSION_SSL3_0, hello, 13u);
    aead_tls_record_clear(&ctx);

    /* TLS 1.0: same layout, different version inside the MAC input. */
    AEAD_CHECK(aead_tls_record_init(&ctx, AEAD_TLS_VERSION_TLS1_0, s, &keys, 0u)
               == AEAD_OK);
    check_vector(&ctx, &tls10_vectors[0], 0u, 23u, AEAD_TLS_VERSION_TLS1_0, hello, 13u);
    aead_tls_record_clear(&ctx);
}

/* ------------------------------------------------------------------ */
/* Tamper detection and constant-failure discipline                    */
/* ------------------------------------------------------------------ */

AEAD_TEST(tls_record_tamper)
{
    aead_tls_record_ctx ctx;
    aead_tls_record_keys keys;
    const aead_tls_suite_info *s;
    const uint8_t hello[13] = { 'h','e','l','l','o',' ','w','o','r','l','d','!','!' };
    uint8_t body[256];
    uint8_t back[256];
    uint8_t hdr[5];
    uint8_t got_type = 0u;
    size_t body_len = 0u;
    size_t back_len = 0u;
    size_t i;
    int all_failed = 1;

    s = aead_tls_suite_find(0x1301u);
    AEAD_CHECK(s != NULL);
    if (s == NULL) {
        return;
    }
    keys.key = K13_AES;   keys.key_len = 16u;
    keys.iv = IV13;       keys.iv_len = 12u;
    keys.mac_key = NULL;  keys.mac_key_len = 0u;

    AEAD_CHECK(aead_tls_record_init(&ctx, AEAD_TLS_VERSION_TLS1_3, s, &keys, 0u)
               == AEAD_OK);
    make_header(hdr, 22u, AEAD_TLS_VERSION_TLS1_3, 1u);
    AEAD_CHECK(aead_tls_record_seal(&ctx, 0u, 22u, hdr, sizeof(hdr), hello, 13u,
                                    body, sizeof(body), &body_len) == AEAD_OK);

    /* Every single-bit flip anywhere in the body must be rejected, and must
     * return the same code so a caller cannot build an oracle. */
    for (i = 0u; i < body_len; i++) {
        uint8_t save = body[i];
        uint8_t bit;
        for (bit = 0u; bit < 8u; bit++) {
            body[i] = (uint8_t)(save ^ (uint8_t)(1u << bit));
            if (aead_tls_record_open(&ctx, 0u, hdr, sizeof(hdr), body, body_len, back,
                                     sizeof(back), &back_len, &got_type)
                != AEAD_ERR_AUTH_FAILED) {
                all_failed = 0;
            }
        }
        body[i] = save;
    }
    AEAD_CHECK_MSG(all_failed, "every bit flip must be AUTH_FAILED");

    /* Wrong sequence number must also fail (nonce is bound to seq). */
    AEAD_CHECK(aead_tls_record_open(&ctx, 1u, hdr, sizeof(hdr), body, body_len, back,
                                    sizeof(back), &back_len, &got_type)
               == AEAD_ERR_AUTH_FAILED);
    /* Wrong AAD (header) must fail: change the legacy_version byte. */
    {
        uint8_t bad[5];

        make_header(bad, 23u, AEAD_TLS_VERSION_TLS1_3, 1u);
        bad[2] = 0x01u;
        AEAD_CHECK(aead_tls_record_open(&ctx, 0u, bad, sizeof(bad), body,
                                        body_len, back, sizeof(back),
                                        &back_len, &got_type)
                   == AEAD_ERR_AUTH_FAILED);
    }
    aead_tls_record_clear(&ctx);
}

AEAD_TEST(tls_record_cbc_tamper)
{
    aead_tls_record_ctx ctx;
    aead_tls_record_keys keys;
    const aead_tls_suite_info *s;
    const uint8_t hello[13] = { 'h','e','l','l','o',' ','w','o','r','l','d','!','!' };
    uint8_t body[256];
    uint8_t back[256];
    uint8_t hdr[5];
    uint8_t got_type = 0u;
    size_t body_len = 0u;
    size_t back_len = 0u;
    size_t i;
    int all_failed = 1;

    s = aead_tls_suite_find(0x002Fu);
    AEAD_CHECK(s != NULL);
    if (s == NULL) {
        return;
    }
    keys.key = K_CBC;        keys.key_len = 16u;
    keys.iv = IV_CBC;        keys.iv_len = 16u;
    keys.mac_key = MK_SHA1;  keys.mac_key_len = 20u;

    AEAD_CHECK(aead_tls_record_init(&ctx, AEAD_TLS_VERSION_TLS1_2, s, &keys, 0u)
               == AEAD_OK);
    make_header(hdr, 23u, AEAD_TLS_VERSION_TLS1_2, 0u);
    AEAD_CHECK(aead_tls_record_seal(&ctx, 0u, 23u, hdr, sizeof(hdr), hello, 13u,
                                    body, sizeof(body), &body_len) == AEAD_OK);

    /* Flipping a byte in the last ciphertext block changes the padding; the
     * result must be AUTH_FAILED, not a distinguishable padding error. */
    for (i = 0u; i < body_len; i++) {
        uint8_t save = body[i];
        body[i] = (uint8_t)(save ^ 0x01u);
        if (aead_tls_record_open(&ctx, 0u, hdr, sizeof(hdr), body, body_len, back,
                                 sizeof(back), &back_len, &got_type)
            != AEAD_ERR_AUTH_FAILED) {
            all_failed = 0;
        }
        body[i] = save;
    }
    AEAD_CHECK_MSG(all_failed, "CBC tamper must be AUTH_FAILED everywhere");

    /* A valid record with the wrong seq must fail: the MAC covers seq. */
    AEAD_CHECK(aead_tls_record_open(&ctx, 9u, hdr, sizeof(hdr), body, body_len, back,
                                    sizeof(back), &back_len, &got_type)
               == AEAD_ERR_AUTH_FAILED);
    aead_tls_record_clear(&ctx);
}

/* ------------------------------------------------------------------ */
/* Contract behaviour                                                  */
/* ------------------------------------------------------------------ */

AEAD_TEST(tls_record_contract)
{
    aead_tls_record_ctx ctx;
    aead_tls_record_keys keys;
    const aead_tls_suite_info *s;
    uint8_t buf[64];
    uint8_t hdr[5];
    size_t len = 0u;
    uint8_t type = 0u;

    s = aead_tls_suite_find(0x1301u);
    AEAD_CHECK(s != NULL);
    if (s == NULL) {
        return;
    }

    make_header(hdr, 23u, AEAD_TLS_VERSION_TLS1_3, 1u);

    /* NULL checks. */
    AEAD_CHECK(aead_tls_record_init(NULL, AEAD_TLS_VERSION_TLS1_3, s, &keys, 0u)
               == AEAD_ERR_NULL_PTR);
    keys.key = NULL; keys.key_len = 16u; keys.iv = IV13; keys.iv_len = 12u;
    keys.mac_key = NULL; keys.mac_key_len = 0u;
    AEAD_CHECK(aead_tls_record_init(&ctx, AEAD_TLS_VERSION_TLS1_3, s, &keys, 0u)
               == AEAD_ERR_NULL_PTR);
    keys.key = K13_AES;
    AEAD_CHECK(aead_tls_record_init(&ctx, AEAD_TLS_VERSION_TLS1_3, NULL, &keys, 0u)
               == AEAD_ERR_NULL_PTR);

    /* Version / suite mismatch. */
    AEAD_CHECK(aead_tls_record_init(&ctx, AEAD_TLS_VERSION_TLS1_2, s, &keys, 0u)
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_tls_record_init(&ctx, 0x9999u, s, &keys, 0u)
               == AEAD_ERR_INVALID_ARG);

    /* Wrong key length. */
    keys.key_len = 32u;
    AEAD_CHECK(aead_tls_record_init(&ctx, AEAD_TLS_VERSION_TLS1_3, s, &keys, 0u)
               == AEAD_ERR_KEY_LEN);
    keys.key_len = 16u;

    /* SCSV is not a cipher. */
    {
        const aead_tls_suite_info *scsv = aead_tls_suite_find(0x00FFu);

        AEAD_CHECK(scsv != NULL);
        if (scsv != NULL) {
            AEAD_CHECK(aead_tls_record_init(&ctx, AEAD_TLS_VERSION_TLS1_2, scsv,
                                            &keys, 0u) == AEAD_ERR_INVALID_ARG);
        }
    }

    /* A cleared context must be rejected. */
    AEAD_CHECK(aead_tls_record_init(&ctx, AEAD_TLS_VERSION_TLS1_3, s, &keys, 0u)
               == AEAD_OK);
    aead_tls_record_clear(&ctx);
    AEAD_CHECK(aead_tls_record_seal(&ctx, 0u, 22u, hdr, sizeof(hdr), buf, 1u, buf,
                                    sizeof(buf), &len) == AEAD_ERR_STATE);
    AEAD_CHECK(aead_tls_record_open(&ctx, 0u, hdr, sizeof(hdr), buf, 1u, buf,
                                    sizeof(buf), &len, &type) == AEAD_ERR_STATE);

    /* Buffer too small is reported, not overrun. */
    AEAD_CHECK(aead_tls_record_init(&ctx, AEAD_TLS_VERSION_TLS1_3, s, &keys, 0u)
               == AEAD_OK);
    AEAD_CHECK(aead_tls_record_seal(&ctx, 0u, 22u, hdr, sizeof(hdr), buf, 20u, buf,
                                    10u, &len) == AEAD_ERR_BUFFER_TOO_SMALL);
    aead_tls_record_clear(&ctx);

    /* Bound is never an underestimate. */
    {
        size_t pt;

        for (pt = 0u; pt <= 2048u; pt += 37u) {
            size_t bound = aead_tls_record_seal_bound(s, pt);
            size_t got = 0u;
            uint8_t big[4096];

            AEAD_CHECK(bound >= pt);
            AEAD_CHECK(aead_tls_record_init(&ctx, AEAD_TLS_VERSION_TLS1_3, s,
                                            &keys, 0u) == AEAD_OK);
            AEAD_CHECK(aead_tls_record_seal(&ctx, 0u, 23u, hdr, sizeof(hdr), big, pt,
                                            big, bound, &got) == AEAD_OK);
            AEAD_CHECK(got <= bound);
            aead_tls_record_clear(&ctx);
        }
    }
    AEAD_CHECK(aead_tls_record_seal_bound(NULL, 100u) == 0u);

    /* clear() is idempotent and NULL-safe. */
    aead_tls_record_clear(NULL);
    aead_tls_record_init(&ctx, AEAD_TLS_VERSION_TLS1_3, s, &keys, 0u);
    aead_tls_record_clear(&ctx);
    aead_tls_record_clear(&ctx);
}
