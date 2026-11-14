/*
 * des_openssl_diff.c -- differential test of DES-EDE3 against OpenSSL 3.0.13.
 *
 * The library's own tests compare the accelerated kernel with the portable
 * kernel; this harness adds the independent implementation.  It is a manual
 * executable (not part of CTest) because it is the only test in the tree that
 * links libcrypto, exactly like tests/x86/bench_ossl.c.
 *
 * Coverage:
 *   - every boundary length in the task list, including the ones that are not
 *     a multiple of the 8-byte block (those must be rejected by our API and
 *     are not fed to OpenSSL);
 *   - at least 600 valid random cases, each with a fresh random 24-byte key
 *     and fresh random input bytes (non-broadcast);
 *   - encryption and decryption in both directions (ours -> OpenSSL,
 *     OpenSSL -> ours).
 *
 * Build (from the repository root):
 *   gcc -O3 -std=c99 -Iinclude -Isrc/core -Isrc/x86 \
 *       -o des_openssl_diff tests/x86/des_openssl_diff.c \
 *       build/sp26-des/libaead.a -lcrypto
 * Run:
 *   ./des_openssl_diff
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_internal.h"
#include "aead_soft_internal.h"

#include <aead/aead_des.h>

#include <openssl/evp.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_BYTES 65536u
#define VALID_CASES 600u

static uint64_t g_rng = 0x243f6a8885a308d3ULL;

static uint64_t rnd64(void)
{
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 7;
    g_rng ^= g_rng << 17;
    return g_rng;
}

static void rnd_bytes(uint8_t *p, size_t n)
{
    size_t i;

    for (i = 0u; i < n; i++) {
        p[i] = (uint8_t)(rnd64() >> 24);
    }
}

static int openssl_ecb(const uint8_t *key, const uint8_t *in, size_t len,
                       uint8_t *out, int decrypt)
{
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    int outl = 0;
    int ok;

    if (ctx == NULL) {
        return 0;
    }
    ok = decrypt ? EVP_DecryptInit_ex(ctx, EVP_des_ede3_ecb(), NULL, key, NULL)
                 : EVP_EncryptInit_ex(ctx, EVP_des_ede3_ecb(), NULL, key, NULL);
    if (ok != 1) {
        EVP_CIPHER_CTX_free(ctx);
        return 0;
    }
    EVP_CIPHER_CTX_set_padding(ctx, 0);
    ok = decrypt ? EVP_DecryptUpdate(ctx, out, &outl, in, (int)len)
                 : EVP_EncryptUpdate(ctx, out, &outl, in, (int)len);
    if (ok != 1 || (size_t)outl != len) {
        EVP_CIPHER_CTX_free(ctx);
        return 0;
    }
    EVP_CIPHER_CTX_free(ctx);
    return 1;
}

int main(void)
{
    static const size_t boundary[] = {
        0u, 1u, 15u, 16u, 17u, 31u, 32u, 63u, 64u, 65u, 511u, 512u, 513u,
        8191u, 8192u, 8193u, 65535u, 65536u, 65537u
    };
    static uint8_t in[MAX_BYTES];
    static uint8_t ours[MAX_BYTES];
    static uint8_t ossl[MAX_BYTES];
    static uint8_t back[MAX_BYTES];
    uint8_t key[AEAD_DES_EDE3_KEY_SIZE];
    aead_des_ede3_key k;
    unsigned cases = 0u;
    unsigned failures = 0u;
    size_t i;

    printf("DES-EDE3 differential against OpenSSL %s\n",
           OpenSSL_version(OPENSSL_VERSION));

    /* Boundary lengths.  The non-block-multiple lengths must be rejected by
     * our ECB entry point; the valid ones must match OpenSSL. */
    for (i = 0u; i < sizeof(boundary) / sizeof(boundary[0]); i++) {
        size_t len = boundary[i];

        rnd_bytes(key, sizeof(key));
        rnd_bytes(in, len > MAX_BYTES ? MAX_BYTES : len);
        if (aead_des_ede3_init(&k, key, sizeof(key)) != AEAD_OK) {
            printf("init failed\n");
            return 1;
        }
        if (len == 0u || len % 8u != 0u) {
            aead_status st = aead_des_ede3_ecb_encrypt(&k, in, len, ours,
                                                       sizeof(ours));
            aead_status want = len == 0u ? AEAD_ERR_INVALID_ARG
                                         : AEAD_ERR_INCOMPLETE_BLOCK;

            if (st != want) {
                printf("boundary %zu: status %d, want %d\n", len, (int)st,
                       (int)want);
                failures++;
            }
            cases++;
            aead_des_ede3_clear(&k);
            continue;
        }
        if (!openssl_ecb(key, in, len, ossl, 0)) {
            printf("OpenSSL encrypt failed at %zu bytes\n", len);
            return 1;
        }
        if (aead_des_ede3_ecb_encrypt(&k, in, len, ours, sizeof(ours)) !=
            AEAD_OK) {
            printf("our encrypt failed at %zu bytes\n", len);
            return 1;
        }
        if (memcmp(ours, ossl, len) != 0) {
            printf("encrypt mismatch at %zu bytes\n", len);
            failures++;
        }
        if (aead_des_ede3_ecb_decrypt(&k, ossl, len, back, sizeof(back)) !=
            AEAD_OK) {
            printf("our decrypt failed at %zu bytes\n", len);
            return 1;
        }
        if (memcmp(back, in, len) != 0) {
            printf("decrypt mismatch at %zu bytes\n", len);
            failures++;
        }
        cases++;
        aead_des_ede3_clear(&k);
    }

    /* Random valid cases.  The length is chosen from a spread that always
     * includes at least one whole 128-block group, so the accelerated path is
     * exercised. */
    for (i = 0u; i < VALID_CASES; i++) {
        static const size_t lens[] = {
            1024u, 1032u, 2040u, 2048u, 4096u, 8192u, 16384u, 65536u
        };
        size_t len = lens[i % (sizeof(lens) / sizeof(lens[0]))];

        rnd_bytes(key, sizeof(key));
        rnd_bytes(in, len);
        if (aead_des_ede3_init(&k, key, sizeof(key)) != AEAD_OK) {
            printf("init failed\n");
            return 1;
        }
        if (!openssl_ecb(key, in, len, ossl, 0)) {
            printf("OpenSSL encrypt failed at %zu bytes\n", len);
            return 1;
        }
        if (aead_des_ede3_ecb_encrypt(&k, in, len, ours, sizeof(ours)) !=
            AEAD_OK) {
            printf("our encrypt failed at %zu bytes\n", len);
            return 1;
        }
        if (memcmp(ours, ossl, len) != 0) {
            printf("random encrypt mismatch at case %u, %zu bytes\n", cases,
                   len);
            failures++;
        }
        if (!openssl_ecb(key, ours, len, ossl, 1)) {
            printf("OpenSSL decrypt failed at %zu bytes\n", len);
            return 1;
        }
        if (memcmp(ossl, in, len) != 0) {
            printf("OpenSSL decrypt mismatch at case %u\n", cases);
            failures++;
        }
        if (aead_des_ede3_ecb_decrypt(&k, ours, len, back, sizeof(back)) !=
            AEAD_OK) {
            printf("our decrypt failed at %zu bytes\n", len);
            return 1;
        }
        if (memcmp(back, in, len) != 0) {
            printf("random decrypt mismatch at case %u, %zu bytes\n", cases,
                   len);
            failures++;
        }
        cases++;
        aead_des_ede3_clear(&k);
    }

    printf("cases: %u, failures: %u\n", cases, failures);
    return failures == 0u ? 0 : 1;
}
