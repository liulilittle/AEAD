/*
 * snippet_c_quickstart.c -- minimal C example, compiled by
 * scripts/check-doc-snippets.sh.
 *
 * Referenced from docs/guide/quickstart.zh.md and .en.md.
 */
#include <aead/aead.h>

#include <stdio.h>
#include <string.h>

int main(void)
{
    uint8_t key_bytes[16];
    uint8_t nonce[12];
    uint8_t aad[16];
    uint8_t plaintext[64];
    uint8_t ciphertext[64];
    uint8_t recovered[64];
    uint8_t tag[16];
    aead_key key;
    aead_status st;

    memset(key_bytes, 0x11, sizeof(key_bytes));
    memset(nonce, 0x22, sizeof(nonce));
    memset(aad, 0x33, sizeof(aad));
    memset(plaintext, 0x44, sizeof(plaintext));

    st = aead_key_init(&key, AEAD_CIPHER_AES_128, key_bytes, sizeof(key_bytes));
    if (st != AEAD_OK) {
        fprintf(stderr, "key_init: %s\n", aead_status_str(st));
        return 1;
    }

    st = aead_gcm_seal(&key, nonce, sizeof(nonce), aad, sizeof(aad), plaintext,
                       sizeof(plaintext), ciphertext, sizeof(ciphertext), tag,
                       sizeof(tag));
    if (st != AEAD_OK) {
        fprintf(stderr, "seal: %s\n", aead_status_str(st));
        aead_key_clear(&key);
        return 1;
    }

    st = aead_gcm_open(&key, nonce, sizeof(nonce), aad, sizeof(aad), ciphertext,
                       sizeof(ciphertext), recovered, sizeof(recovered), tag,
                       sizeof(tag));
    if (st != AEAD_OK) {
        fprintf(stderr, "open: %s\n", aead_status_str(st));
        aead_key_clear(&key);
        return 1;
    }

    if (memcmp(recovered, plaintext, sizeof(plaintext)) != 0) {
        fputs("round trip mismatch\n", stderr);
        aead_key_clear(&key);
        return 1;
    }

    printf("ok: %zu bytes, tag %u bytes\n", sizeof(plaintext),
           (unsigned)sizeof(tag));
    aead_key_clear(&key);
    return 0;
}
