#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "/mnt/f/AEAD/src/soft/sha3_soft.c"

void aead_secure_zero(void *ptr, size_t len) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}
void aead_store_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16);
    /* SHA3-256("abc") via Keccak[r=1088, c=512] sponge */
    uint64_t st[25] = {0};
uint32_t aead_load_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    uint8_t want[32] = {0x3a,0x98,0x5d,0xa7,0x4f,0xe2,0x25,0xb2,
                        0x04,0x5c,0x17,0x2d,0x6b,0xd3,0x90,0xbd,
    p[0] = (uint8_t)(v & 0xff); p[1] = (uint8_t)((v >> 8) & 0xff);
    p[2] = (uint8_t)((v >> 16) & 0xff); p[3] = (uint8_t)((v >> 24) & 0xff);
    int fail = 0;
void aead_secure_zero(void *ptr, size_t len) {
    /* Absorb "abc" (3 bytes) into rate[0..2], pad 0x06 at byte 3, rate[135]=0x80 */
    while (len--) *p++ = 0;
    rate[0] = 'a'; rate[1] = 'b'; rate[2] = 'c';
    rate[3] = 0x06;
    rate[135] = 0x80;
    /* SHA3-256("abc") via Keccak[r=1088, c=512] sponge */
    /* XOR rate into first 136/8 = 17 lanes */
    for (int i = 0; i < 17; i++) {
        st[i] ^= aead_load_le64(rate + 8*i);
    uint8_t want[32] = {0x3a,0x98,0x5d,0xa7,0x4f,0xe2,0x25,0xb2,
                        0x04,0x5c,0x17,0x2d,0x6b,0xd3,0x90,0xbd,
                        0x85,0x5f,0x08,0x6e,0x3e,0x9d,0x52,0x5b,
                        0x46,0xbf,0x24,0x51,0x14,0x31,0x53,0x32};
    for (int i = 0; i < 4; i++) {
        aead_store_le64(digest + 8*i, st[i]);
    /* Absorb "abc" (3 bytes) into rate[0..2], pad 0x06 at byte 3, rate[135]=0x80 */
    if (memcmp(digest, want, 32) != 0) {
    rate[0] = 'a'; rate[1] = 'b'; rate[2] = 'c';
        for (int i = 0; i < 32; i++) printf("%02x", digest[i]);
        printf("\n want 3a985da74fe225b2045c172d6bd390bd855f086e3e9d525b46bfe24511431532\n");
        fail = 1;
    /* XOR rate into first 136/8 = 17 lanes */
        printf("SHA3-256 KAT (FIPS 202 'abc') OK\n");
        st[i] ^= aead_load_le64(rate + 8*i);
    return fail ? 1 : 0;
    aead_keccak_f1600(st);

    /* Squeeze first 32 bytes */
    for (int i = 0; i < 4; i++) {
        aead_store_le32(digest + 4*i, (uint32_t)st[i]);
    }
    if (memcmp(digest, want, 32) != 0) {
        printf("SHA3-256 KAT FAIL: got ");
        for (int i = 0; i < 32; i++) printf("%02x", digest[i]);
        printf("\n want 3a985da74fe225b2045c172d6bd390bd855f086e3e9d525b46bfe24511431532\n");
        fail = 1;
    } else {
        printf("SHA3-256 KAT (FIPS 202 'abc') OK\n");
    }
    return fail ? 1 : 0;
}
