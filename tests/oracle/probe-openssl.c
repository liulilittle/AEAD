/*
 * probe-openssl.c -- capability and semantics probe for the OpenSSL test oracle.
 *
 * This program is NOT part of the library.  It exists only to record, in a
 * reproducible way, which primitives the local OpenSSL build exposes and how it
 * behaves on the edge cases the oracle has to model (XTS short data units, SIV
 * tag placement, OCB nonce rules, CCM L/tag combinations, MAC availability).
 *
 * Build:  gcc -std=c99 -O2 -Wall -Wextra -Werror -o probe-openssl probe-openssl.c -lcrypto
 * Run:    ./probe-openssl
 */
#include <stdio.h>
#include <string.h>
#include <openssl/evp.h>
#include <openssl/err.h>
#include <openssl/opensslv.h>
#include <openssl/core_names.h>
#include <openssl/params.h>
#include <openssl/kdf.h>

static void hexline(const char *label, const unsigned char *b, int n)
{
    int i;
    printf("%s", label);
    if (n == 0) {
        printf("-");
    } else {
        for (i = 0; i < n; i++)
            printf("%02x", b[i]);
    }
    printf("\n");
}

static const char *yesno(int v)
{
    return v ? "YES" : "no";
}

static void probe_fetch(void)
{
    static const char *names[] = {
        "AES-128-ECB", "AES-128-CBC", "AES-128-CFB128", "AES-128-OFB",
        "AES-128-CTR", "AES-128-XTS", "AES-128-GCM", "AES-128-CCM",
        "AES-128-OCB", "AES-128-SIV", "AES-128-GCM-SIV",
        "AES-192-OCB", "AES-256-OCB", "AES-192-SIV", "AES-256-SIV",
        "SM4-ECB", "SM4-CBC", "SM4-CFB128", "SM4-OFB", "SM4-CTR",
        "SM4-GCM", "SM4-CCM", "SM4-XTS",
        "ChaCha20", "ChaCha20-Poly1305",
        NULL
    };
    static const char *macs[] = { "POLY1305", "GMAC", "CMAC", NULL };
    static const char *kdfs[] = { "HKDF", NULL };
    int i;

    printf("## cipher availability (EVP_CIPHER_fetch, provider=default)\n");
    for (i = 0; names[i]; i++) {
        EVP_CIPHER *c = EVP_CIPHER_fetch(NULL, names[i], NULL);
        printf("%-20s %s\n", names[i], yesno(c != NULL));
        EVP_CIPHER_free(c);
    }
    printf("\n## MAC availability (EVP_MAC_fetch)\n");
    for (i = 0; macs[i]; i++) {
        EVP_MAC *m = EVP_MAC_fetch(NULL, macs[i], NULL);
        printf("%-20s %s\n", macs[i], yesno(m != NULL));
        EVP_MAC_free(m);
    }
    printf("\n## KDF availability (EVP_KDF_fetch)\n");
    for (i = 0; kdfs[i]; i++) {
        EVP_KDF *k = EVP_KDF_fetch(NULL, kdfs[i], NULL);
        printf("%-20s %s\n", kdfs[i], yesno(k != NULL));
        EVP_KDF_free(k);
    }
    printf("\n## legacy one-shot accessors\n");
    printf("EVP_aes_128_ocb        %s\n", yesno(EVP_aes_128_ocb() != NULL));
    printf("EVP_aes_128_xts        %s\n", yesno(EVP_aes_128_xts() != NULL));
    printf("EVP_chacha20           %s\n", yesno(EVP_chacha20() != NULL));
    printf("EVP_chacha20_poly1305  %s\n", yesno(EVP_chacha20_poly1305() != NULL));
    printf("EVP_sm4_ecb            %s\n", yesno(EVP_sm4_ecb() != NULL));
    printf("(EVP_sm4_gcm / EVP_sm4_ccm do not exist in the 3.0 headers; use EVP_CIPHER_fetch)\n");
    printf("(EVP_aes_128_siv / EVP_aes_128_gcm_siv have no legacy accessor in 3.0)\n");
}

/* XTS: which data-unit lengths are accepted, and is the result reversible? */
static void probe_xts(void)
{
    unsigned char key[64], tweak[16], pt[64], ct[96], back[96];
    int i, len;

    for (i = 0; i < 64; i++) key[i] = (unsigned char)i;
    for (i = 0; i < 16; i++) tweak[i] = (unsigned char)(0x10 + i);

    printf("\n## XTS (AES-128-XTS) short data-unit behaviour\n");
    printf("len  enc_init enc_update enc_final outlen  dec_ok  roundtrip\n");
    for (len = 0; len <= 20; len++) {
        EVP_CIPHER_CTX *c;
        int outl = 0, outl2 = 0, ok1, ok2, ok3, d1, d2, dl = 0, dl2 = 0, rt = 0;

        for (i = 0; i < len; i++) pt[i] = (unsigned char)i;
        memset(ct, 0, sizeof(ct));
        c = EVP_CIPHER_CTX_new();
        ok1 = EVP_EncryptInit_ex(c, EVP_aes_128_xts(), NULL, key, tweak);
        ok2 = EVP_EncryptUpdate(c, ct, &outl, pt, len);
        ok3 = EVP_EncryptFinal_ex(c, ct + outl, &outl2);
        EVP_CIPHER_CTX_free(c);

        c = EVP_CIPHER_CTX_new();
        d1 = EVP_DecryptInit_ex(c, EVP_aes_128_xts(), NULL, key, tweak);
        d2 = EVP_DecryptUpdate(c, back, &dl, ct, outl + outl2);
        if (d2)
            d2 = EVP_DecryptFinal_ex(c, back + dl, &dl2);
        EVP_CIPHER_CTX_free(c);
        if (ok1 && ok2 && ok3 && d1 && d2 && dl + dl2 == len && memcmp(back, pt, (size_t)len) == 0)
            rt = 1;

        printf("%-4d %-8d %-10d %-9d %-7d %-7d %d\n",
               len, ok1, ok2, ok3, outl + outl2, d2, rt);
        ERR_clear_error();
    }
}

/* SIV: key is double length, IV must be absent, tag is the output prefix. */
static void probe_siv(void)
{
    unsigned char key[64], aad1[16], aad2[8], pt[32], out[96], back[96];
    int i, outl = 0, outl2 = 0;
    EVP_CIPHER *siv = EVP_CIPHER_fetch(NULL, "AES-128-SIV", NULL);
    EVP_CIPHER_CTX *c;

    if (siv == NULL) {
        printf("\n## SIV\nAES-128-SIV unavailable\n");
        return;
    }
    for (i = 0; i < 64; i++) key[i] = (unsigned char)i;
    for (i = 0; i < 16; i++) aad1[i] = (unsigned char)(0xa0 + i);
    for (i = 0; i < 8; i++) aad2[i] = (unsigned char)(0xb0 + i);
    for (i = 0; i < 32; i++) pt[i] = (unsigned char)(0x50 + i);

    printf("\n## SIV (AES-128-SIV, key=32 bytes)\n");
    c = EVP_CIPHER_CTX_new();
    printf("init(iv=NULL)           %d\n", EVP_EncryptInit_ex(c, siv, NULL, key, NULL));
    printf("init(iv=12 bytes)       %d (expect failure)\n",
           EVP_EncryptInit_ex(c, siv, NULL, key, (const unsigned char *)"0123456789ab"));
    EVP_CIPHER_CTX_free(c);

    c = EVP_CIPHER_CTX_new();
    EVP_EncryptInit_ex(c, siv, NULL, key, NULL);
    printf("aad1 update             %d\n", EVP_EncryptUpdate(c, NULL, &outl, aad1, 16));
    printf("aad2 update             %d\n", EVP_EncryptUpdate(c, NULL, &outl, aad2, 8));
    printf("pt update               %d\n", EVP_EncryptUpdate(c, out, &outl, pt, 32));
    printf("final                   %d (outl2=%d)\n", EVP_EncryptFinal_ex(c, out + outl, &outl2), outl2);
    printf("total outlen            %d (expect 48 = 16 tag + 32 ct)\n", outl + outl2);
    hexline("out                     ", out, outl + outl2);
    printf("first16 == tag?         (see below, decrypt roundtrip)\n");
    EVP_CIPHER_CTX_free(c);

    /* decrypt: input is tag||ct */
    c = EVP_CIPHER_CTX_new();
    {
        int dl = 0, dl2 = 0, ok;
        EVP_DecryptInit_ex(c, siv, NULL, key, NULL);
        EVP_DecryptUpdate(c, NULL, &dl, aad1, 16);
        EVP_DecryptUpdate(c, NULL, &dl, aad2, 8);
        ok = EVP_DecryptUpdate(c, back, &dl, out, outl + outl2);
        dl2 = EVP_DecryptFinal_ex(c, back + dl, &dl2);
        printf("decrypt(tag||ct)        upd=%d fin=%d outlen=%d roundtrip=%d\n",
               ok, dl2, dl + dl2, (dl + dl2 == 32) && memcmp(back, pt, 32) == 0);
        if (ok && dl > 0)
            hexline("recovered pt            ", back, dl);
        EVP_CIPHER_CTX_free(c);
    }
    EVP_CIPHER_free(siv);
}

/* OCB: nonce lengths accepted, tag length control. */
static void probe_ocb(void)
{
    unsigned char key[16], pt[32], ct[64], tag[16];
    int nlen;
    int i;

    printf("\n## OCB (AES-128-OCB) nonce length behaviour\n");
    printf("nonce_len set_ivlen key_init enc_update get_tag\n");
    for (nlen = 0; nlen <= 16; nlen++) {
        unsigned char iv[16];
        EVP_CIPHER_CTX *c = EVP_CIPHER_CTX_new();
        int outl = 0, r1, r2, r3, r4 = 0;

        for (i = 0; i < 16; i++) key[i] = (unsigned char)i;
        for (i = 0; i < 16; i++) iv[i] = (unsigned char)(0x20 + i);
        for (i = 0; i < 32; i++) pt[i] = (unsigned char)i;
        r1 = EVP_EncryptInit_ex(c, EVP_aes_128_ocb(), NULL, NULL, NULL);
        r2 = EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_AEAD_SET_IVLEN, nlen, NULL);
        r3 = EVP_EncryptInit_ex(c, NULL, NULL, key, iv);
        r4 = (r3 == 1) ? EVP_EncryptUpdate(c, ct, &outl, pt, 32) : 0;
        if (r4 == 1) {
            int outl2 = 0;
            EVP_EncryptFinal_ex(c, ct + outl, &outl2);
            r4 = EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_AEAD_GET_TAG, 16, tag);
        }
        printf("%-9d %-11d %-8d %-10d %d\n", nlen, r1, r2, r3, r4);
        EVP_CIPHER_CTX_free(c);
        ERR_clear_error();
    }
}

/* CCM: L = 15 - nonce_len, tag length 4..16 even. */
static void probe_ccm(void)
{
    unsigned char key[16], pt[24], ct[64], tag[16];
    int nlen, tlen, i;

    printf("\n## CCM (AES-128-CCM) nonce/tag matrix\n");
    printf("nonce_len L  taglen set_ivlen set_tag key_init upd fin get_tag\n");
    for (nlen = 6; nlen <= 14; nlen++) {
        for (tlen = 4; tlen <= 16; tlen += 2) {
            EVP_CIPHER_CTX *c = EVP_CIPHER_CTX_new();
            unsigned char iv[16];
            int outl = 0, r2, r3, r4 = 0, r5 = 0, r6 = 0;

            for (i = 0; i < 16; i++) key[i] = (unsigned char)i;
            for (i = 0; i < 16; i++) iv[i] = (unsigned char)(0x30 + i);
            for (i = 0; i < 24; i++) pt[i] = (unsigned char)i;
            r2 = EVP_EncryptInit_ex(c, EVP_aes_128_ccm(), NULL, NULL, NULL);
            r2 = EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_CCM_SET_IVLEN, nlen, NULL);
            r3 = EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_CCM_SET_TAG, tlen, NULL);
            r4 = EVP_EncryptInit_ex(c, NULL, NULL, key, iv);
            if (r4 == 1) {
                r5 = EVP_EncryptUpdate(c, ct, &outl, pt, 24);
                if (r5 == 1)
                    r6 = EVP_EncryptFinal_ex(c, ct + outl, &outl);
                if (r6 == 1)
                    r6 = EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_CCM_GET_TAG, tlen, tag);
            }
            printf("%-9d %-2d %-6d %-10d %-7d %-8d %-3d %-3d %d\n",
                   nlen, 15 - nlen, tlen, r2, r3, r4, r5, r6, r6);
            EVP_CIPHER_CTX_free(c);
            ERR_clear_error();
        }
    }
}

/* GCM: nonce length 1..64 and tag length 4..16. */
static void probe_gcm(void)
{
    unsigned char key[16], pt[24], ct[64], tag[16];
    int nlen, tlen, i;

    printf("\n## GCM (AES-128-GCM) nonce/tag matrix\n");
    printf("nonce_len taglen set_ivlen key_init upd fin get_tag\n");
    for (nlen = 1; nlen <= 64; nlen++) {
        unsigned char iv[64];
        for (i = 0; i < 64; i++) iv[i] = (unsigned char)(0x40 + i);
        for (i = 0; i < 16; i++) key[i] = (unsigned char)i;
        for (i = 0; i < 24; i++) pt[i] = (unsigned char)i;
        for (tlen = 4; tlen <= 16; tlen += 4) {
            EVP_CIPHER_CTX *c = EVP_CIPHER_CTX_new();
            int outl = 0, r2, r3, r4 = 0, r5 = 0;
            r2 = EVP_EncryptInit_ex(c, EVP_aes_128_gcm(), NULL, NULL, NULL);
            r2 = EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_GCM_SET_IVLEN, nlen, NULL);
            r3 = EVP_EncryptInit_ex(c, NULL, NULL, key, iv);
            if (r3 == 1) {
                r4 = EVP_EncryptUpdate(c, ct, &outl, pt, 24);
                if (r4 == 1) {
                    int outl2 = 0;
                    r4 = EVP_EncryptFinal_ex(c, ct + outl, &outl2);
                }
                r5 = EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_GCM_GET_TAG, tlen, tag);
            }
            if (nlen <= 2 || nlen == 12 || nlen == 16 || nlen == 60 || nlen == 64)
                printf("%-9d %-6d %-10d %-8d %-3d %-3d %d\n",
                       nlen, tlen, r2, r3, r4, r5, r5);
            EVP_CIPHER_CTX_free(c);
            ERR_clear_error();
        }
    }
    printf("(rows printed only for nonce_len 1,2,12,16,60,64; all 1..64 were attempted)\n");
}

static void probe_chacha(void)
{
    unsigned char key[32], iv[16], pt[16], ct[32];
    int i, outl = 0;
    EVP_CIPHER_CTX *c;

    printf("\n## ChaCha20 / Poly1305\n");
    for (i = 0; i < 32; i++) key[i] = (unsigned char)i;
    for (i = 0; i < 16; i++) iv[i] = (unsigned char)i;
    for (i = 0; i < 16; i++) pt[i] = 0;
    c = EVP_CIPHER_CTX_new();
    printf("EVP_chacha20 key=32 iv=16   init=%d ",
           EVP_EncryptInit_ex(c, EVP_chacha20(), NULL, key, iv));
    printf("upd=%d fin=%d\n", EVP_EncryptUpdate(c, ct, &outl, pt, 16),
           EVP_EncryptFinal_ex(c, ct + outl, &outl));
    hexline("keystream16             ", ct, 16);
    EVP_CIPHER_CTX_free(c);

    c = EVP_CIPHER_CTX_new();
    printf("EVP_chacha20 key=32 iv=12   init=%d (12-byte IV accepted as counter||nonce prefix)\n",
           EVP_EncryptInit_ex(c, EVP_chacha20(), NULL, key, iv));
    EVP_CIPHER_CTX_free(c);

    c = EVP_CIPHER_CTX_new();
    printf("EVP_chacha20_poly1305 iv=12 init=%d ",
           EVP_EncryptInit_ex(c, EVP_chacha20_poly1305(), NULL, key, iv));
    EVP_CIPHER_CTX_free(c);

    {
        EVP_MAC *m = EVP_MAC_fetch(NULL, "POLY1305", NULL);
        EVP_MAC_CTX *mc;
        unsigned char tag[16];
        size_t outl2 = 0;
        OSSL_PARAM params[2];
        printf("POLY1305 EVP_MAC_fetch      %s\n", yesno(m != NULL));
        if (m) {
            mc = EVP_MAC_CTX_new(m);
            params[0] = OSSL_PARAM_construct_octet_string(OSSL_MAC_PARAM_KEY, key, 32);
            params[1] = OSSL_PARAM_construct_end();
            printf("POLY1305 init               %d\n", EVP_MAC_init(mc, NULL, 0, params));
            printf("POLY1305 update             %d\n", EVP_MAC_update(mc, pt, 16));
            printf("POLY1305 final              %d\n", EVP_MAC_final(mc, tag, &outl2, 16));
            hexline("tag                     ", tag, (int)outl2);
            EVP_MAC_CTX_free(mc);
        }
        EVP_MAC_free(m);
    }
}

static void probe_mac(void)
{
    unsigned char key[32], iv[12], msg[16], out[32];
    int i;
    size_t outl = 0;
    EVP_MAC *m;
    EVP_MAC_CTX *mc;
    OSSL_PARAM params[4];

    printf("\n## CMAC / GMAC via EVP_MAC\n");
    for (i = 0; i < 32; i++) key[i] = (unsigned char)i;
    for (i = 0; i < 12; i++) iv[i] = (unsigned char)i;
    for (i = 0; i < 16; i++) msg[i] = (unsigned char)i;

    m = EVP_MAC_fetch(NULL, "CMAC", NULL);
    if (m) {
        mc = EVP_MAC_CTX_new(m);
        params[0] = OSSL_PARAM_construct_utf8_string(OSSL_MAC_PARAM_CIPHER, "AES-128-CBC", 0);
        params[1] = OSSL_PARAM_construct_end();
        printf("CMAC(AES-128) init=%d upd=%d fin=%d ",
               EVP_MAC_init(mc, key, 16, params),
               EVP_MAC_update(mc, msg, 16),
               EVP_MAC_final(mc, out, &outl, 32));
        hexline("tag=", out, (int)outl);
        EVP_MAC_CTX_free(mc);
    } else {
        printf("CMAC unavailable\n");
    }
    EVP_MAC_free(m);

    m = EVP_MAC_fetch(NULL, "GMAC", NULL);
    if (m) {
        mc = EVP_MAC_CTX_new(m);
        params[0] = OSSL_PARAM_construct_utf8_string(OSSL_MAC_PARAM_CIPHER, "AES-128-GCM", 0);
        params[1] = OSSL_PARAM_construct_octet_string(OSSL_MAC_PARAM_KEY, key, 16);
        params[2] = OSSL_PARAM_construct_octet_string(OSSL_MAC_PARAM_IV, iv, 12);
        params[3] = OSSL_PARAM_construct_end();
        printf("GMAC(AES-128) init=%d upd=%d fin=%d ",
               EVP_MAC_init(mc, NULL, 0, params),
               EVP_MAC_update(mc, msg, 16),
               EVP_MAC_final(mc, out, &outl, 32));
        hexline("tag=", out, (int)outl);
        EVP_MAC_CTX_free(mc);
    } else {
        printf("GMAC unavailable\n");
    }
    EVP_MAC_free(m);
}

int main(void)
{
    printf("# OpenSSL probe report\n\n");
    printf("OpenSSL version: %s\n", OpenSSL_version(OPENSSL_VERSION));
    printf("Build: %s\n\n", OpenSSL_version(OPENSSL_CFLAGS));
    probe_fetch();
    probe_xts();
    probe_siv();
    probe_ocb();
    probe_ccm();
    probe_gcm();
    probe_chacha();
    probe_mac();
    return 0;
}
