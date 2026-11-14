#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "/mnt/f/AEAD/src/soft/poly1305_soft.c"

void aead_secure_zero(void *ptr, size_t len) {
    volatile uint8_t *p = (volatile uint8_t *)ptr;
    while (len--) *p++ = 0;
}
uint32_t aead_aes_inc_ctr(uint8_t *ctr) { (void)ctr; return 0; }
int main(void) {
    uint8_t key[32] = {0x85,0xd6,0xbe,0x78,0x57,0x55,0x6d,0x33,
    uint8_t key[32] = {0x85,0xd6,0xbe,0x78,0x57,0x55,0x6d,0x33,
                       0x7f,0x44,0x52,0xfe,0x42,0xd5,0x06,0xa8,
                       0x4a,0xbf,0x6a,0xfd,0x41,0x49,0xf5,0x1b};
                       0x4a,0xbf,0x6a,0xfd,0x41,0x49,0xf5,0x1b};
    const char *msg = "Cryptographic Forum Research Group";
    uint8_t want[16] = {0xa8,0x06,0x1d,0xc1,0x30,0x51,0x36,0x6c,
                        0x6c,0x22,0xb8,0xba,0xf0,0xc0,0x12,0x7a};
                        0x6c,0x22,0xb8,0xba,0xf0,0xc0,0x12,0x7a};
    int fail = 0;
    aead_poly1305_soft(tag, key, (const uint8_t *)msg, strlen(msg));
    aead_poly1305_soft(tag, key, (const uint8_t *)msg, strlen(msg));
        printf("POLY1305 KAT FAIL: got ");
        for (int i = 0; i < 16; i++) printf("%02x", tag[i]);
        for (int i = 0; i < 16; i++) printf("%02x", tag[i]);
        printf(" want a8061dc1305136c6c22b8baf0c0127a9\n");
        fail = 1;
        printf("POLY1305 KAT (RFC 8439 §2.5.2) OK\n");
        printf("POLY1305 KAT (RFC 8439 §2.5.2) OK\n");
    }
    return fail ? 1 : 0;
    return fail ? 1 : 0;
}
