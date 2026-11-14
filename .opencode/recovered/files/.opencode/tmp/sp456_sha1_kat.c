#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "/mnt/f/AEAD/src/soft/sha1_soft.c"

uint32_t aead_load_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}
void aead_store_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);  p[3] = (uint8_t)(v);
}
void aead_secure_zero(void *ptr, size_t len) {
    volatile uint8_t *p = (volatile uint8_t *)ptr;
    while (len--) *p++ = 0;
}

int main(void) {
    uint32_t s[5] = {0x67452301,0xefcdab89,0x98badcfe,0x10325476,0xc3d2e1f0};
    uint8_t digest[20];
    uint8_t want[20] = {0xa9,0x99,0x3e,0x36,0x47,0x06,0x81,0x6b,
                        0xab,0x3e,0x25,0x71,0x78,0x50,0xc2,0x6c,
                        0x9c,0xdb,0x0d,0x89};
    uint8_t msg[3] = {'a','b','c'};
    uint8_t block[64];
    uint32_t w[80];
    int fail = 0;

    memset(block, 0, 64);
    memcpy(block, msg, 3);
    block[3] = 0x80;
    block[56]=0;block[57]=0;block[58]=0;block[59]=0;
    block[60]=0;block[61]=0;block[62]=0;block[63]=24;
    aead_sha1_block(s, block, w);
    for (int i = 0; i < 5; i++) {
        aead_store_be32(digest + 4*i, s[i]);
    }
    if (memcmp(digest, want, 20) != 0) {
        printf("SHA-1 KAT FAIL: got ");
        for (int i = 0; i < 20; i++) printf("%02x", digest[i]);
        printf(" want a9993e364706816aba3e25717850c26c9cd0d89d\n");
        fail = 1;
    } else {
        printf("SHA-1 KAT (FIPS 180-4 'abc') OK\n");
    }
    return fail ? 1 : 0;
}

