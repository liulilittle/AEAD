#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "/mnt/f/AEAD/src/soft/sha256_soft.c"

uint32_t aead_load_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}
void aead_store_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);  p[3] = (uint8_t)(v);
}
uint32_t aead_rotr32(uint32_t v, unsigned n) {
    return (v >> n) | (v << (32 - n));
}
void aead_secure_zero(void *ptr, size_t len) {
    volatile uint8_t *p = (volatile uint8_t *)ptr;
    while (len--) *p++ = 0;
}

int main(void) {
    uint8_t state[32];
    uint8_t digest[32];
    uint8_t want[32] = {0xba,0x78,0x16,0xbf,0x8f,0x01,0xcf,0xea,
                        0x41,0x41,0x40,0xde,0x5d,0xae,0x22,0x23,
                        0xb0,0x03,0x61,0xa3,0x96,0x17,0x7a,0x9c,
                        0xb4,0x10,0xff,0x61,0xf2,0x00,0x15,0xad};
    int fail = 0;

    /* SHA-256 of "abc" */
    uint32_t s[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
                     0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    uint8_t msg[3] = {'a','b','c'};
    uint8_t block[64];
    uint32_t w[64];
    memset(block, 0, 64);
    memcpy(block, msg, 3);
    block[3] = 0x80;
    block[56] = 0; block[57] = 0; block[58] = 0; block[59] = 0;
    block[60] = 0; block[61] = 0; block[62] = 0; block[63] = 24; /* 3*8 */
    aead_sha256_block(s, block, w);
    for (int i = 0; i < 8; i++) {
        aead_store_be32(digest + 4*i, s[i]);
    }
    if (memcmp(digest, want, 32) != 0) {
        printf("SHA-256 KAT FAIL: got ");
        for (int i = 0; i < 32; i++) printf("%02x", digest[i]);
        printf(" want ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\n");
        fail = 1;
    } else {
        printf("SHA-256 KAT (FIPS 180-4 'abc') OK\n");
    }

    return fail ? 1 : 0;
}

