/* Cross-architecture output equality.
 *
 * Every architecture runs its own test suite, and every suite checks against
 * KAT/OpenSSL.  That still leaves one hole: if the PORTABLE reference itself
 * differed per architecture (endianness, unaligned loads, a different code path
 * selected by a compile-time macro), each suite could pass while the library
 * produced different bytes on different machines.  Interop would then fail in
 * the field and no single-architecture test would ever see it.
 *
 * This program prints a fixed digest of many operations, so the same binary
 * built for x86-64, aarch64 and armv7 must print identical lines.  Comparing
 * the OUTPUT TEXT across qemu targets is the check.
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "aead/aead.h"
#include "aead/aead_digest.h"
#include "aead/aead_pq.h"

static uint8_t g_key[32];
static uint8_t g_nonce[16];
static uint8_t g_aad[37];
static uint8_t g_pt[777];
static uint8_t g_ct[900];
static uint8_t g_tag[16];
static uint8_t g_out[777];

/* FNV-1a over everything printed, so a single line summarises each family. */
static uint64_t g_acc = 1469598103934665603ULL;

static void mix(const void *p, size_t n)
{
    const uint8_t *b = (const uint8_t *)p;
    size_t i;

    for (i = 0; i < n; i++) {
        g_acc ^= b[i];
        g_acc *= 1099511628211ULL;
    }
}

static void report(const char *what)
{
    printf("%-22s %016llx\n", what, (unsigned long long)g_acc);
    g_acc = 1469598103934665603ULL;
}

int main(void)
{
    aead_key k;
    size_t i;
    unsigned n;

    for (i = 0; i < sizeof(g_key); i++) g_key[i] = (uint8_t)(i * 7u + 1u);
    for (i = 0; i < sizeof(g_nonce); i++) g_nonce[i] = (uint8_t)(i * 11u + 3u);
    for (i = 0; i < sizeof(g_aad); i++) g_aad[i] = (uint8_t)(i * 13u + 5u);
    for (i = 0; i < sizeof(g_pt); i++) g_pt[i] = (uint8_t)(i * 17u + 9u);

    if (aead_key_init(&k, AEAD_CIPHER_AES_128, g_key, 16) != AEAD_OK) {
        printf("key_init failed\n");
        return 1;
    }

    /* GCM at sizes that cross every bulk threshold. */
    {
        static const size_t lens[] = { 0, 1, 15, 16, 17, 63, 64, 255, 256, 512,
                                       777 };
        for (n = 0; n < sizeof(lens) / sizeof(lens[0]); n++) {
            size_t len = lens[n];
            if (aead_gcm_seal(&k, g_nonce, 12, g_aad, sizeof(g_aad), g_pt, len,
                              g_ct, sizeof(g_ct), g_tag, 16) != AEAD_OK) {
                printf("gcm seal failed\n");
                return 1;
            }
            mix(g_ct, len);
            mix(g_tag, 16);
            if (aead_gcm_open(&k, g_nonce, 12, g_aad, sizeof(g_aad), g_ct, len,
                              g_out, sizeof(g_out), g_tag, 16) != AEAD_OK) {
                printf("gcm open failed\n");
                return 1;
            }
            mix(g_out, len);
        }
        report("gcm");
    }

    /* CCM, EAX, OCB, SIV, GCM-SIV. */
    if (aead_ccm_seal(&k, g_nonce, 12, g_aad, sizeof(g_aad), g_pt, 777, g_ct,
                      sizeof(g_ct), g_tag, 16) == AEAD_OK) {
        mix(g_ct, 777); mix(g_tag, 16); report("ccm");
    }
    if (aead_eax_seal(&k, g_nonce, 12, g_aad, sizeof(g_aad), g_pt, 777, g_ct,
                      sizeof(g_ct), g_tag, 16) == AEAD_OK) {
        mix(g_ct, 777); mix(g_tag, 16); report("eax");
    }
    if (aead_ocb_seal(&k, g_nonce, 12, g_aad, sizeof(g_aad), g_pt, 777, g_ct,
                      sizeof(g_ct), g_tag, 16) == AEAD_OK) {
        mix(g_ct, 777); mix(g_tag, 16); report("ocb");
    }
    {
        aead_siv_key sk2;

        /* SIV needs 32 bytes of key material for AES-128-SIV. */
        if (aead_siv_key_init(&sk2, AEAD_CIPHER_AES_128, g_key, 32) == AEAD_OK) {
            if (aead_siv_seal(&sk2, g_nonce, 12, g_aad, sizeof(g_aad), g_pt,
                              777, g_ct, sizeof(g_ct), g_tag, 16) == AEAD_OK) {
                mix(g_ct, 777); mix(g_tag, 16); report("siv");
            }
            if (aead_gcm_siv_seal(&sk2, g_nonce, 12, g_aad, sizeof(g_aad),
                                  g_pt, 777, g_ct, sizeof(g_ct), g_tag,
                                  16) == AEAD_OK) {
                mix(g_ct, 777); mix(g_tag, 16); report("gcm_siv");
            }
            aead_siv_key_clear(&sk2);
        }
    }

    /* Digests: every algorithm, one fixed input. */
    {
        static const aead_digest_alg algs[] = {
            AEAD_DIGEST_MD5, AEAD_DIGEST_SHA1, AEAD_DIGEST_SHA224,
            AEAD_DIGEST_SHA256, AEAD_DIGEST_SHA384, AEAD_DIGEST_SHA512,
            AEAD_DIGEST_SHA512_224, AEAD_DIGEST_SHA512_256,
            AEAD_DIGEST_SHA3_224, AEAD_DIGEST_SHA3_256, AEAD_DIGEST_SHA3_384,
            AEAD_DIGEST_SHA3_512, AEAD_DIGEST_BLAKE2B, AEAD_DIGEST_BLAKE2S,
            AEAD_DIGEST_SM3, AEAD_DIGEST_ASCON_HASH256
        };
        uint8_t md[64];

        for (n = 0; n < sizeof(algs) / sizeof(algs[0]); n++) {
            size_t outlen = 64;
            if (aead_digest(algs[n], g_pt, sizeof(g_pt), md, sizeof(md),
                            &outlen) != AEAD_OK) {
                printf("digest %u failed\n", n);
                return 1;
            }
            mix(md, outlen);
        }
        report("digests");
    }

    /* SHAKE with several output lengths. */
    {
        static const size_t lens[] = { 1, 16, 32, 100, 168, 1000 };
        uint8_t buf[1000];

        for (n = 0; n < sizeof(lens) / sizeof(lens[0]); n++) {
            if (aead_shake128(g_pt, sizeof(g_pt), buf, lens[n]) != AEAD_OK) {
                printf("shake128 failed\n");
                return 1;
            }
            mix(buf, lens[n]);
        }
        report("shake128");
    }

    /* ML-KEM deterministic keygen/encaps. */
    {
        static uint8_t pk[1568], sk[3168], ct[1568], ss[32];
        uint8_t d[32], z[32], m[32];

        for (i = 0; i < 32; i++) { d[i] = (uint8_t)(i + 1); z[i] = (uint8_t)(i + 101); m[i] = (uint8_t)(i + 201); }
        if (aead_pq_mlkem_keygen_derand(AEAD_PQ_KEM_MLKEM_768, d, z, pk,
                                        sizeof(pk), sk, sizeof(sk)) == AEAD_OK) {
            mix(pk, 1184); mix(sk, 2400);
            if (aead_pq_mlkem_encaps_derand(AEAD_PQ_KEM_MLKEM_768, pk, 1184, m,
                                            ct, sizeof(ct), ss) == AEAD_OK) {
                mix(ct, 1088); mix(ss, 32);
            }
            report("mlkem768");
        }
    }

    return 0;
}
