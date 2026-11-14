/*
 * snippet_security.c -- the two-pass safe-decrypt recipe and the failure
 * contract.
 *
 * Streaming decryption emits tentative plaintext.  When the plaintext must
 * never be observable on failure, either:
 *   (a) use the one-shot API, which zeroises the whole out buffer on
 *       AEAD_ERR_AUTH_FAILED, or
 *   (b) verify the tag first with AEAD_FLAG_VERIFY_ONLY, then decrypt.
 */
#include <aead/aead.h>

#include <stdio.h>
#include <string.h>

int main(void)
{
    uint8_t key_bytes[16];
    uint8_t nonce[12];
    uint8_t plaintext[64];
    uint8_t ciphertext[64];
    uint8_t recovered[64];
    uint8_t tag[16];
    uint8_t tampered[16];
    aead_key key;
    aead_aead_params p;
    aead_status st;
    size_t i;

    memset(key_bytes, 0x11, sizeof(key_bytes));
    memset(nonce, 0x22, sizeof(nonce));
    memset(plaintext, 0x44, sizeof(plaintext));

    if (aead_key_init(&key, AEAD_CIPHER_AES_128, key_bytes, sizeof(key_bytes)) !=
        AEAD_OK) {
        return 1;
    }
    if (aead_gcm_seal(&key, nonce, sizeof(nonce), NULL, 0, plaintext,
                      sizeof(plaintext), ciphertext, sizeof(ciphertext), tag,
                      sizeof(tag)) != AEAD_OK) {
        return 1;
    }

    /* ---- (a) one-shot: a failed open zeroises the whole out buffer ---- */
    memcpy(tampered, tag, sizeof(tag));
    tampered[3] ^= 0x80u;
    memset(recovered, 0xAA, sizeof(recovered));
    st = aead_gcm_open(&key, nonce, sizeof(nonce), NULL, 0, ciphertext,
                       sizeof(ciphertext), recovered, sizeof(recovered),
                       tampered, sizeof(tampered));
    if (st != AEAD_ERR_AUTH_FAILED) {
        fprintf(stderr, "expected auth failure, got %s\n", aead_status_str(st));
        return 1;
    }
    for (i = 0; i < sizeof(recovered); i++) {
        if (recovered[i] != 0u) {
            fputs("out buffer was not zeroised on auth failure\n", stderr);
            return 1;
        }
    }
    printf("one-shot failure zeroised %zu bytes\n", sizeof(recovered));

    /* ---- (b) two-pass: verify first, then decrypt ---- */
    memset(&p, 0, sizeof(p));
    p.mode = AEAD_MODE_GCM;
    p.key = &key;
    p.nonce = nonce;
    p.nonce_len = sizeof(nonce);
    p.in = ciphertext;
    p.in_len = sizeof(ciphertext);
    p.tag = tampered;
    p.tag_len = sizeof(tampered);
    p.flags = AEAD_FLAG_VERIFY_ONLY;

    st = aead_open(&p);
    printf("verify-only pass: %s\n", aead_status_str(st));
    if (st != AEAD_ERR_AUTH_FAILED) {
        return 1;
    }

    /* Only after the tag is accepted is the plaintext produced. */
    p.tag = tag;
    p.out = recovered;
    p.out_cap = sizeof(recovered);
    p.flags = AEAD_FLAG_NONE;
    st = aead_open(&p);
    if (st != AEAD_OK || memcmp(recovered, plaintext, sizeof(plaintext)) != 0) {
        fputs("second pass failed\n", stderr);
        return 1;
    }
    printf("two-pass decrypt ok\n");

    aead_key_clear(&key);
    return 0;
}
