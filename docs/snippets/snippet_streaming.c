/*
 * snippet_streaming.c -- fragmented AEAD in C.
 *
 * Shows the two rules that matter: *out_len may be less than the input length
 * (OCB holds back up to 15 bytes), and streaming decryption output is
 * tentative until final_decrypt() returns AEAD_OK.
 */
#include <aead/aead.h>

#include <stdio.h>
#include <string.h>

int main(void)
{
    uint8_t key_bytes[32];
    uint8_t nonce[12];
    uint8_t aad[24];
    uint8_t plaintext[1000];
    uint8_t ciphertext[1000];
    uint8_t recovered[1000];
    uint8_t chunk[1024];
    uint8_t tag[16];
    aead_key key;
    aead_gcm_stream enc;
    aead_gcm_stream dec;
    aead_status st;
    size_t off;
    size_t produced;
    size_t total;

    memset(key_bytes, 0x11, sizeof(key_bytes));
    memset(nonce, 0x22, sizeof(nonce));
    memset(aad, 0x33, sizeof(aad));
    memset(plaintext, 0x44, sizeof(plaintext));

    st = aead_key_init(&key, AEAD_CIPHER_AES_256, key_bytes, sizeof(key_bytes));
    if (st != AEAD_OK) {
        return 1;
    }

    /* Encrypt: total lengths unknown, so both *_known flags are 0. */
    st = aead_gcm_stream_init(&enc, &key, nonce, sizeof(nonce),
                              sizeof(aad), 1, sizeof(plaintext), 1,
                              sizeof(tag));
    if (st != AEAD_OK) {
        return 1;
    }
    if (aead_gcm_stream_aad(&enc, aad, sizeof(aad)) != AEAD_OK) {
        return 1;
    }

    total = 0;
    for (off = 0; off < sizeof(plaintext);) {
        size_t n = sizeof(plaintext) - off;
        if (n > 37) {
            n = 37; /* deliberately not a multiple of the block size */
        }
        st = aead_gcm_stream_update(&enc, plaintext + off, n, chunk,
                                    sizeof(chunk), &produced);
        if (st != AEAD_OK) {
            return 1;
        }
        /* Never assume produced == n; append exactly what was produced. */
        memcpy(ciphertext + total, chunk, produced);
        total += produced;
        off += n;
    }
    st = aead_gcm_stream_final_encrypt(&enc, chunk, sizeof(chunk), &produced,
                                       tag, sizeof(tag));
    if (st != AEAD_OK) {
        return 1;
    }
    memcpy(ciphertext + total, chunk, produced);
    total += produced;

    if (total != sizeof(plaintext)) {
        fputs("ciphertext length mismatch\n", stderr);
        return 1;
    }

    /* Decrypt: same fragmentation.  Nothing is trustworthy until final. */
    st = aead_gcm_stream_init_decrypt(&dec, &key, nonce, sizeof(nonce),
                                      sizeof(aad), 1, total, 1, sizeof(tag));
    if (st != AEAD_OK) {
        return 1;
    }
    if (aead_gcm_stream_aad(&dec, aad, sizeof(aad)) != AEAD_OK) {
        return 1;
    }

    total = 0;
    for (off = 0; off < sizeof(ciphertext);) {
        size_t n = sizeof(ciphertext) - off;
        if (n > 37) {
            n = 37;
        }
        st = aead_gcm_stream_update(&dec, ciphertext + off, n, chunk,
                                    sizeof(chunk), &produced);
        if (st != AEAD_OK) {
            return 1;
        }
        memcpy(recovered + total, chunk, produced);
        total += produced;
        off += n;
    }
    st = aead_gcm_stream_final_decrypt(&dec, chunk, sizeof(chunk), &produced,
                                       tag, sizeof(tag));
    if (st != AEAD_OK) {
        /* Discard every tentative byte. */
        memset(recovered, 0, sizeof(recovered));
        fprintf(stderr, "auth failed: %s\n", aead_status_str(st));
        return 1;
    }
    memcpy(recovered + total, chunk, produced);
    total += produced;

    if (memcmp(recovered, plaintext, sizeof(plaintext)) != 0) {
        fputs("round trip mismatch\n", stderr);
        return 1;
    }

    printf("streamed %zu bytes in 37-byte fragments\n", total);
    aead_gcm_stream_clear(&enc);
    aead_gcm_stream_clear(&dec);
    aead_key_clear(&key);
    return 0;
}
