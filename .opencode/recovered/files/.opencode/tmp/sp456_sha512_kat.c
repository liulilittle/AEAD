#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "/mnt/f/AEAD/src/soft/sha512_soft.c"

void aead_secure_zero(void *ptr, size_t len) {
    volatile uint8_t *p = (volatile uint8_t *)ptr;
    while (len--) *p++ = 0;
}

int main(void) {
    uint64_t s[8] = {0x6a09e667f3bcc908ull,0xbb67ae8584caa73bull,
                     0x3c6ef372fe94f82bull,0xa54ff53a5f1d36f1ull,
                     0x510e527fade682d1ull,0x9b05688c2b3e6c1full,
                     0x1f83d9abfb41bd6bull,0x5be0cd19137e2179ull};
    uint8_t digest[64];
    uint8_t want[64] = {0xdd,0xaf,0x35,0xa1,0x93,0x61,0x7a,0xbc,
                        0xac,0x41,0x73,0x49,0xae,0x20,0x41,0x31,
                        0x12,0xe6,0xfa,0x4e,0x89,0xa9,0x7e,0xa2,
                        0x0a,0x9e,0xee,0xe6,0x4b,0x55,0xd3,0x9a,
                        0x21,0x99,0x2a,0x27,0x4f,0xc1,0xa8,0x36,
                        0xba,0x3c,0x23,0xa3,0xfe,0xeb,0xbd,0x45,
                        0x4d,0x44,0x23,0x64,0x3c,0xe8,0x0e,0x2a,
                        0x9a,0xac,0x94,0xfa,0x54,0xca,0x49,0xaf};
    uint8_t msg[3] = {'a','b','c'};
    uint8_t block[128];
    uint64_t w[16];
    int fail = 0;

    memset(block, 0, 128);
    memcpy(block, msg, 3);
    block[3] = 0x80;
    block[127] = 24; /* 3*8 bits */
    aead_sha512_block(s, block, w);
        aead_store_be64(digest + 8*i, s[i]);
        aead_store_be64(digest + 8*i, s[i]);
    if (memcmp(digest, want, 64) != 0) {
        printf("SHA-512 KAT FAIL: got ");
        printf("SHA-512 KAT FAIL: memcmp=%d\n", memcmp(digest, want, 64));
        printf("\n want ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f\n");
            if (digest[i] != want[i]) {
                printf("  digest[%d]=%02x want[%d]=%02x DIFF\n", i, digest[i], i, want[i]);
        printf("SHA-512 KAT (FIPS 180-4 'abc') OK\n");
        }
    return fail ? 1 : 0;
    } else {
        printf("SHA-512 KAT (FIPS 180-4 'abc') OK\n");
    }
    return fail ? 1 : 0;
}
