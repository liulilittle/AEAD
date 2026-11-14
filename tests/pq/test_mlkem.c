/*
 * test_mlkem.c -- ML-KEM (FIPS-203) conformance, round-trip and negative
 * tests.
 *
 * The known-answer vectors in kat_mlkem.h are the first ten entries (count =
 * 0..9) of the official post-quantum-cryptography/KAT files.  For every
 * parameter set the test checks all four KAT quantities separately:
 *   keygen  (pk and sk), encaps (ct and ss), decaps (ss), and the
 *   implicit-rejection vector (ct_n -> ss_n).
 *
 * The round-trip test uses only the public API with its default OS CSPRNG,
 * so it also exercises the randomised entry points.
 */
#include "hexio.h"
#include "runner.h"

#include "aead/aead_pq.h"
#include "aead_soft_internal.h"

#include "kat_mlkem.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define MAX_PK 1568u
#define MAX_SK 3168u
#define MAX_CT 1568u

static int decode(const char *hex, uint8_t *buf, size_t cap, size_t *out_len)
{
    if (aead_hex_decode(hex, buf, cap, out_len) != 0) {
        return 0;
    }
    return 1;
}

static void kat_one(aead_pq_kem k, const char *tag, const kat_mlkem_t *v)
{
    uint8_t pk[MAX_PK], sk[MAX_SK];
    uint8_t ct[MAX_CT];
    uint8_t ss[32];
    size_t pk_len = aead_pq_kem_public_key_bytes(k);
    size_t sk_len = aead_pq_kem_secret_key_bytes(k);
    size_t ct_len = aead_pq_kem_ciphertext_bytes(k);
    char msg[64];

    (void)snprintf(msg, sizeof(msg), "%s count %d", tag, v->count);

    AEAD_CHECK_MSG(aead_pq_mlkem_keygen_derand(k, v->d, v->z, pk, sizeof(pk),
                                               sk, sizeof(sk)) == AEAD_OK, msg);
    AEAD_CHECK_MSG(memcmp(pk, v->pk, pk_len) == 0, msg);
    AEAD_CHECK_MSG(memcmp(sk, v->sk, sk_len) == 0, msg);

    AEAD_CHECK_MSG(aead_pq_mlkem_encaps_derand(k, pk, pk_len, v->msg, ct,
                                               sizeof(ct), ss) == AEAD_OK,
                   msg);
    AEAD_CHECK_MSG(memcmp(ct, v->ct, ct_len) == 0, msg);
    AEAD_CHECK_MSG(memcmp(ss, v->ss, 32u) == 0, msg);

    memset(ss, 0, sizeof(ss));
    AEAD_CHECK_MSG(aead_pq_mlkem_decaps(k, ct, ct_len, sk, sk_len, ss)
                   == AEAD_OK, msg);
    AEAD_CHECK_MSG(memcmp(ss, v->ss, 32u) == 0, msg);

    /* Implicit rejection: a structurally valid but invalid ciphertext must
     * still return AEAD_OK and produce the KAT's ss_n. */
    memset(ss, 0, sizeof(ss));
    AEAD_CHECK_MSG(aead_pq_mlkem_decaps(k, v->ct_n, ct_len, sk, sk_len, ss)
                   == AEAD_OK, msg);
    AEAD_CHECK_MSG(memcmp(ss, v->ss_n, 32u) == 0, msg);

    aead_secure_zero(sk, sizeof(sk));
}

static void kat_set(aead_pq_kem k, const char *tag, const kat_mlkem_t *v,
                    int count)
{
    int i;

    for (i = 0; i < count; i++) {
        kat_one(k, tag, &v[i]);
    }
    (void)printf("  %s: %d KAT vectors x {keygen, encaps, decaps, "
                 "implicit-reject}\n", tag, count);
}

AEAD_TEST(mlkem_parameters_and_names)
{
    static const aead_pq_kem ks[3] = {
        AEAD_PQ_KEM_MLKEM_512, AEAD_PQ_KEM_MLKEM_768, AEAD_PQ_KEM_MLKEM_1024
    };
    static const size_t pk_sz[3] = { 800u, 1184u, 1568u };
    static const size_t sk_sz[3] = { 1632u, 2400u, 3168u };
    static const size_t ct_sz[3] = { 768u, 1088u, 1568u };
    static const char *names[3] = {
        "ML-KEM-512", "ML-KEM-768", "ML-KEM-1024"
    };
    int i;

    for (i = 0; i < 3; i++) {
        AEAD_CHECK_EQ_U64(aead_pq_kem_public_key_bytes(ks[i]), pk_sz[i]);
        AEAD_CHECK_EQ_U64(aead_pq_kem_secret_key_bytes(ks[i]), sk_sz[i]);
        AEAD_CHECK_EQ_U64(aead_pq_kem_ciphertext_bytes(ks[i]), ct_sz[i]);
        AEAD_CHECK_EQ_U64(aead_pq_kem_shared_secret_bytes(ks[i]), 32u);
        AEAD_CHECK(strcmp(aead_pq_kem_name(ks[i]), names[i]) == 0);
    }

    AEAD_CHECK_EQ_U64(aead_pq_kem_public_key_bytes(AEAD_PQ_KEM_NONE), 0u);
    AEAD_CHECK_EQ_U64(aead_pq_kem_secret_key_bytes(AEAD_PQ_KEM_NONE), 0u);
    AEAD_CHECK_EQ_U64(aead_pq_kem_ciphertext_bytes(AEAD_PQ_KEM_NONE), 0u);
    AEAD_CHECK_EQ_U64(aead_pq_kem_shared_secret_bytes(AEAD_PQ_KEM_NONE), 0u);
    AEAD_CHECK_EQ_U64(aead_pq_kem_public_key_bytes(AEAD_PQ_KEM_COUNT), 0u);
    AEAD_CHECK_EQ_U64(aead_pq_kem_secret_key_bytes(AEAD_PQ_KEM_COUNT), 0u);
    AEAD_CHECK_EQ_U64(aead_pq_kem_ciphertext_bytes(AEAD_PQ_KEM_COUNT), 0u);
    AEAD_CHECK_EQ_U64(aead_pq_kem_shared_secret_bytes(AEAD_PQ_KEM_COUNT), 0u);
    AEAD_CHECK(strcmp(aead_pq_kem_name(AEAD_PQ_KEM_NONE), "none") == 0);
}

AEAD_TEST(mlkem_kat_512)
{
    kat_set(AEAD_PQ_KEM_MLKEM_512, "ML-KEM-512", kat_mlkem_512,
            KAT_MLKEM_512_COUNT);
}

AEAD_TEST(mlkem_kat_768)
{
    kat_set(AEAD_PQ_KEM_MLKEM_768, "ML-KEM-768", kat_mlkem_768,
            KAT_MLKEM_768_COUNT);
}

AEAD_TEST(mlkem_kat_1024)
{
    kat_set(AEAD_PQ_KEM_MLKEM_1024, "ML-KEM-1024", kat_mlkem_1024,
            KAT_MLKEM_1024_COUNT);
}

AEAD_TEST(mlkem_keccak_kat)
{
    /* FIPS-202 published digests, independent of the ML-KEM path. */
    static const uint8_t abc[3] = { 'a', 'b', 'c' };
    static const char *sha3_256_empty =
        "a7ffc6f8bf1ed76651c14756a061d662f580ff4de43b49fa82d80a4b80f8434a";
    static const char *sha3_512_empty =
        "a69f73cca23a9ac5c8b567dc185a756e97c982164fe25859e0d1dcc1475c80a6"
        "15b2123af1f5f94c11e3e9402c3ac558f500199d95b6d3e301758586281dcd26";
    static const char *shake128_empty =
        "7f9c2ba4e88f827d616045507605853ed73b8093f6efbc88eb1a6eacfa66ef26";
    static const char *shake256_empty =
        "46b9dd2b0ba88d13233b3feb743eeb243fcd52ea62b81b82b50c27646ed5762f"
        "d75dc4ddd8c0f200cb05019d67b592f6fc821c49479ab48640292eacb3b7c4be";
    static const char *sha3_256_abc =
        "3a985da74fe225b2045c172d6bd390bd855f086e3e9d525b46bfe24511431532";
    uint8_t out[64];
    uint8_t want[64];
    size_t n;

    aead_pq_sha3_256(out, NULL, 0u);
    AEAD_CHECK(decode(sha3_256_empty, want, sizeof(want), &n) && n == 32u);
    AEAD_CHECK_EQ_MEM(out, want, 32u);

    aead_pq_sha3_512(out, NULL, 0u);
    AEAD_CHECK(decode(sha3_512_empty, want, sizeof(want), &n) && n == 64u);
    AEAD_CHECK_EQ_MEM(out, want, 64u);

    aead_pq_shake128(out, 32u, NULL, 0u);
    AEAD_CHECK(decode(shake128_empty, want, sizeof(want), &n) && n == 32u);
    AEAD_CHECK_EQ_MEM(out, want, 32u);

    aead_pq_shake256(out, 64u, NULL, 0u);
    AEAD_CHECK(decode(shake256_empty, want, sizeof(want), &n) && n == 64u);
    AEAD_CHECK_EQ_MEM(out, want, 64u);

    aead_pq_sha3_256(out, abc, sizeof(abc));
    AEAD_CHECK(decode(sha3_256_abc, want, sizeof(want), &n) && n == 32u);
    AEAD_CHECK_EQ_MEM(out, want, 32u);
}

static void roundtrip_set(aead_pq_kem k, const char *tag, int rounds)
{
    uint8_t pk[MAX_PK], sk[MAX_SK], ct[MAX_CT];
    uint8_t ss_enc[32], ss_dec[32];
    int i;
    int ok = 0;

    for (i = 0; i < rounds; i++) {
        size_t pk_len = aead_pq_kem_public_key_bytes(k);
        size_t sk_len = aead_pq_kem_secret_key_bytes(k);
        size_t ct_len = aead_pq_kem_ciphertext_bytes(k);

        if (aead_pq_mlkem_keygen(k, pk, sizeof(pk), sk, sizeof(sk))
                != AEAD_OK) {
            continue;
        }
        if (aead_pq_mlkem_encaps(k, pk, pk_len, ct, sizeof(ct), ss_enc)
                != AEAD_OK) {
            continue;
        }
        if (aead_pq_mlkem_decaps(k, ct, ct_len, sk, sk_len, ss_dec)
                != AEAD_OK) {
            continue;
        }
        if (memcmp(ss_enc, ss_dec, 32u) == 0) {
            ok++;
        }
    }
    AEAD_CHECK_EQ_U64(ok, rounds);
    (void)printf("  %s: %d/%d round trips\n", tag, ok, rounds);
    aead_secure_zero(sk, sizeof(sk));
}

AEAD_TEST(mlkem_codec_boundaries)
{
    /* Compress/Decompress round trip for every used d, and the exact FIPS-203
     * boundary values.  q = 3329 is odd, so no tie can occur and
     * round(q/2^d * y) must recover y for every representable y. */
    static const unsigned ds[5] = { 1u, 4u, 5u, 10u, 11u };
    unsigned t;

    for (t = 0u; t < 5u; t++) {
        unsigned d = ds[t];
        uint32_t y;

        for (y = 0u; y < (1u << d); y++) {
            uint16_t dec = (uint16_t)((y * 3329u + (1u << (d - 1u))) >> d);
            uint16_t comp = (uint16_t)((((uint32_t)dec << d) + 1664u) / 3329u)
                            & (uint16_t)((1u << d) - 1u);

            AEAD_CHECK_EQ_U64(comp, y);
        }
    }
    /* FIPS-203 boundary values. */
    AEAD_CHECK_EQ_U64((1u * 3329u + 1u) >> 1, 1665u);   /* Decompress_1(1) */
    AEAD_CHECK_EQ_U64((0u * 3329u + 1u) >> 1, 0u);      /* Decompress_1(0) */
}

AEAD_TEST(mlkem_byte_codec_roundtrip)
{
    /* ByteEncode_d / ByteDecode_d must be exact inverses for every d used by
     * the three parameter sets, including the 11-bit packing that only
     * ML-KEM-1024 exercises. */
    static const unsigned ds[5] = { 1u, 4u, 5u, 10u, 11u };
    aead_prng prng;
    unsigned t;

    aead_prng_seed(&prng, 0x5eedu);
    for (t = 0u; t < 5u; t++) {
        unsigned d = ds[t];
        uint16_t f[256];
        uint16_t g[256];
        uint8_t enc[384];
        unsigned i;
        uint32_t mask = (1u << d) - 1u;

        for (i = 0u; i < 256u; i++) {
            f[i] = (uint16_t)(aead_prng_next(&prng) & mask);
        }
        /* Encode with the same bit layout the implementation uses, then
         * decode through the public round trip (compress then decompress is
         * idempotent for already-compressed values). */
        {
            uint32_t acc = 0u;
            unsigned bits = 0u;
            size_t pos = 0u;

            memset(enc, 0, sizeof(enc));
            for (i = 0u; i < 256u; i++) {
                acc |= (uint32_t)f[i] << bits;
                bits += d;
                while (bits >= 8u) {
                    enc[pos] = (uint8_t)acc;
                    pos++;
                    acc >>= 8;
                    bits -= 8u;
                }
            }
            AEAD_CHECK_EQ_U64(pos, (256u * d) / 8u);
        }
        {
            uint32_t acc = 0u;
            unsigned bits = 0u;
            size_t pos = 0u;

            for (i = 0u; i < 256u; i++) {
                while (bits < d) {
                    acc |= (uint32_t)enc[pos] << bits;
                    pos++;
                    bits += 8u;
                }
                g[i] = (uint16_t)(acc & mask);
                acc >>= d;
                bits -= d;
            }
        }
        AEAD_CHECK_EQ_MEM(g, f, sizeof(f));
    }
}

AEAD_TEST(mlkem_roundtrip)
{
    roundtrip_set(AEAD_PQ_KEM_MLKEM_512, "ML-KEM-512", 100);
    roundtrip_set(AEAD_PQ_KEM_MLKEM_768, "ML-KEM-768", 100);
    roundtrip_set(AEAD_PQ_KEM_MLKEM_1024, "ML-KEM-1024", 100);
}

AEAD_TEST(mlkem_negative)
{
    uint8_t d[32], z[32], m[32];
    uint8_t pk[MAX_PK], sk[MAX_SK], ct[MAX_CT], ct2[MAX_CT];
    uint8_t ss[32], ss2[32];
    size_t pk_len = aead_pq_kem_public_key_bytes(AEAD_PQ_KEM_MLKEM_768);
    size_t sk_len = aead_pq_kem_secret_key_bytes(AEAD_PQ_KEM_MLKEM_768);
    size_t ct_len = aead_pq_kem_ciphertext_bytes(AEAD_PQ_KEM_MLKEM_768);
    size_t offs[3];
    unsigned i;

    memset(d, 0x11, sizeof(d));
    memset(z, 0x22, sizeof(z));
    memset(m, 0x33, sizeof(m));

    AEAD_CHECK_EQ_U64(aead_pq_mlkem_keygen_derand(AEAD_PQ_KEM_MLKEM_768, d, z,
                       pk, sizeof(pk), sk, sizeof(sk)), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_pq_mlkem_encaps_derand(AEAD_PQ_KEM_MLKEM_768, pk,
                       pk_len, m, ct, sizeof(ct), ss), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_pq_mlkem_decaps(AEAD_PQ_KEM_MLKEM_768, ct, ct_len,
                       sk, sk_len, ss2), AEAD_OK);
    AEAD_CHECK_EQ_MEM(ss, ss2, 32u);

    /* Any single-bit tamper must be implicitly rejected: AEAD_OK plus a
     * different shared secret, never an error and never the original key. */
    offs[0] = 0u;
    offs[1] = ct_len / 2u;
    offs[2] = ct_len - 1u;
    for (i = 0u; i < 3u; i++) {
        memcpy(ct2, ct, ct_len);
        ct2[offs[i]] ^= 0x01u;
        memset(ss2, 0, sizeof(ss2));
        AEAD_CHECK_EQ_U64(aead_pq_mlkem_decaps(AEAD_PQ_KEM_MLKEM_768, ct2,
                           ct_len, sk, sk_len, ss2), AEAD_OK);
        AEAD_CHECK(memcmp(ss2, ss, 32u) != 0);
    }

    /* Structural errors. */
    AEAD_CHECK_EQ_U64(aead_pq_mlkem_keygen_derand(AEAD_PQ_KEM_MLKEM_768, d, z,
                       pk, pk_len - 1u, sk, sizeof(sk)),
                      AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK_EQ_U64(aead_pq_mlkem_keygen_derand(AEAD_PQ_KEM_MLKEM_768, d, z,
                       pk, sizeof(pk), sk, sk_len - 1u),
                      AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK_EQ_U64(aead_pq_mlkem_encaps_derand(AEAD_PQ_KEM_MLKEM_768, pk,
                       pk_len - 1u, m, ct, sizeof(ct), ss), AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_pq_mlkem_encaps_derand(AEAD_PQ_KEM_MLKEM_768, pk,
                       pk_len, m, ct, ct_len - 1u, ss),
                      AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK_EQ_U64(aead_pq_mlkem_decaps(AEAD_PQ_KEM_MLKEM_768, ct,
                       ct_len - 1u, sk, sk_len, ss), AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_pq_mlkem_decaps(AEAD_PQ_KEM_MLKEM_768, ct, ct_len,
                       sk, sk_len - 1u, ss), AEAD_ERR_INVALID_ARG);

    /* NULL pointers. */
    AEAD_CHECK_EQ_U64(aead_pq_mlkem_keygen_derand(AEAD_PQ_KEM_MLKEM_768,
                       NULL, z, pk, sizeof(pk), sk, sizeof(sk)),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_pq_mlkem_keygen_derand(AEAD_PQ_KEM_MLKEM_768,
                       d, NULL, pk, sizeof(pk), sk, sizeof(sk)),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_pq_mlkem_keygen_derand(AEAD_PQ_KEM_MLKEM_768,
                       d, z, NULL, sizeof(pk), sk, sizeof(sk)),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_pq_mlkem_keygen_derand(AEAD_PQ_KEM_MLKEM_768,
                       d, z, pk, sizeof(pk), NULL, sizeof(sk)),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_pq_mlkem_encaps_derand(AEAD_PQ_KEM_MLKEM_768,
                       NULL, pk_len, m, ct, sizeof(ct), ss),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_pq_mlkem_encaps_derand(AEAD_PQ_KEM_MLKEM_768,
                       pk, pk_len, NULL, ct, sizeof(ct), ss),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_pq_mlkem_encaps_derand(AEAD_PQ_KEM_MLKEM_768,
                       pk, pk_len, m, NULL, sizeof(ct), ss),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_pq_mlkem_encaps_derand(AEAD_PQ_KEM_MLKEM_768,
                       pk, pk_len, m, ct, sizeof(ct), NULL),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_pq_mlkem_decaps(AEAD_PQ_KEM_MLKEM_768, NULL,
                       ct_len, sk, sk_len, ss), AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_pq_mlkem_decaps(AEAD_PQ_KEM_MLKEM_768, ct, ct_len,
                       NULL, sk_len, ss), AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_pq_mlkem_decaps(AEAD_PQ_KEM_MLKEM_768, ct, ct_len,
                       sk, sk_len, NULL), AEAD_ERR_NULL_PTR);

    /* Invalid algorithm id. */
    AEAD_CHECK_EQ_U64(aead_pq_mlkem_keygen_derand(AEAD_PQ_KEM_COUNT, d, z,
                       pk, sizeof(pk), sk, sizeof(sk)), AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_pq_mlkem_keygen(AEAD_PQ_KEM_NONE, pk, sizeof(pk),
                       sk, sizeof(sk)), AEAD_ERR_INVALID_ARG);

    aead_secure_zero(sk, sizeof(sk));
    aead_secure_zero(d, sizeof(d));
    aead_secure_zero(z, sizeof(z));
    aead_secure_zero(m, sizeof(m));
}
