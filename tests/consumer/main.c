#include <aead/aead.h>

#include <stdio.h>
#include <string.h>

int main(void)
{
    uint8_t key[16];
    uint8_t nonce[12];
    uint8_t pt[16];
    uint8_t ct[16];
    uint8_t tag[16];
    aead_key k;
    aead_status st;

    memset(key, 0x11, sizeof(key));
    memset(nonce, 0x22, sizeof(nonce));
    memset(pt, 0x33, sizeof(pt));

    st = aead_key_init(&k, AEAD_CIPHER_AES_128, key, sizeof(key));
    if (st != AEAD_OK) {
        printf("key_init failed: %d\n", (int)st);
        return 1;
    }
    st = aead_gcm_seal(&k, nonce, sizeof(nonce), NULL, 0, pt, sizeof(pt),
                       ct, sizeof(ct), tag, sizeof(tag));
    if (st != AEAD_OK) {
        printf("seal failed: %d\n", (int)st);
        return 1;
    }
    printf("aead consumer ok, tag[0]=%02x\n", tag[0]);
    return 0;
}
