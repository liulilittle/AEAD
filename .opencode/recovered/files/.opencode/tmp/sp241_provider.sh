#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
OUT=.opencode/tmp/sp241-fair
LOG=build/sp241-provider.log
: > "$LOG"

cat > "$OUT/prov.c" <<'CPP'
/* Which OpenSSL implementation does EVP_CIPHER_fetch select for these legacy
   ciphers, and is a legacy-path lookup faster?  If fetch() lands on the
   enc provider's generic (non-assembled) implementation, the doc-era numbers
   are an artefact of the provider, not of the library. */
#include <openssl/evp.h>
#include <openssl/provider.h>
#include <openssl/opensslv.h>
#include <stdio.h>
#include <string.h>
#include <x86intrin.h>

#define SZ (64u*1024u)
static uint8_t pt[SZ], out[SZ];
static uint8_t key16[16];

static uint64_t rd(void){ _mm_lfence(); uint64_t t=__rdtsc(); _mm_lfence(); return t; }

static double time_update(EVP_CIPHER_CTX *c)
{
    double best = 1e30;
    for (int r = 0; r < 9; r++) {
        uint64_t t0 = rd();
        int l = 0;
        EVP_EncryptUpdate(c, out, &l, pt, (int)SZ);
        uint64_t t1 = rd();
        double cpb = (double)(t1 - t0) / SZ;
        if (cpb < best) best = cpb;
    }
    return best;
}

static void probe(const char *name)
{
    const EVP_CIPHER *ci = EVP_CIPHER_fetch(NULL, name, NULL);
    if (!ci) { printf("  %-18s fetch: unavailable\n", name); return; }
    EVP_CIPHER_CTX *c = EVP_CIPHER_CTX_new();
    EVP_EncryptInit_ex(c, ci, NULL, NULL, NULL);
    EVP_CIPHER_CTX_set_padding(c, 0);
    EVP_EncryptInit_ex(c, NULL, NULL, key16, NULL);
    double cpb = time_update(c);
    printf("  %-18s fetch: %8.4f cpb  (implementation: %s)\n", name, cpb,
           EVP_CIPHER_get0_name(ci));
    EVP_CIPHER_CTX_free(c);
    EVP_CIPHER_free((EVP_CIPHER *)ci);

    /* legacy path */
    const EVP_CIPHER *legacy = EVP_get_cipherbyname(name);
    if (legacy) {
        EVP_CIPHER_CTX *c2 = EVP_CIPHER_CTX_new();
        EVP_EncryptInit_ex(c2, legacy, NULL, NULL, NULL);
        EVP_CIPHER_CTX_set_padding(c2, 0);
        EVP_EncryptInit_ex(c2, NULL, NULL, key16, NULL);
        double cpb2 = time_update(c2);
        printf("  %-18s legacy: %8.4f cpb\n", name, cpb2);
        EVP_CIPHER_CTX_free(c2);
    } else {
        printf("  %-18s legacy: unavailable\n", name);
    }
}

int main(void)
{
    for (size_t i = 0; i < SZ; i++) pt[i] = (uint8_t)(i * 31u + 7u);
    for (int i = 0; i < 16; i++) key16[i] = (uint8_t)(0xA0 ^ i);
    printf("OpenSSL %s\n", OPENSSL_VERSION_TEXT);
    printf("providers loaded: default=%d\n", OSSL_PROVIDER_available(NULL, "default"));
    probe("CAMELLIA-128-ECB");
    probe("ARIA-128-ECB");
    probe("DES-EDE3-ECB");
    probe("SEED-ECB");
    probe("RC2-ECB");
    return 0;
}
CPP

gcc -std=c99 -O3 -Iinclude "$OUT/prov.c" -lcrypto -o "$OUT/prov" > "$OUT/provcc.log" 2>&1
echo "cc rc=$?" >> "$LOG"
head -5 "$OUT/provcc.log" >> "$LOG"
if [ -x "$OUT/prov" ]; then
  timeout 300 "$OUT/prov" >> "$LOG" 2>&1
  echo "run rc=$?" >> "$LOG"
fi
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

