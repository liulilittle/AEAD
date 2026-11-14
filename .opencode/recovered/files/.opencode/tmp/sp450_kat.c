#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "src/soft/aes_soft.c"

int main(void) {
    uint8_t key[16] = {0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,
                       0x08,0x09,0x0a,0x0b,0x0c,0x0d,0x0e,0x0f};
    uint8_t pt[16]  = {0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,
                       0x88,0x99,0xaa,0xbb,0xcc,0xdd,0xee,0xff};
    uint8_t want[16] = {0x69,0xc4,0xe0,0xd8,0x6a,0x7b,0x04,0x30,
                        0xd8,0xcd,0xb7,0x80,0x70,0xb4,0xc5,0x5a};
    uint8_t rk[240];
    uint8_t out[16];
    uint8_t back[16];
    unsigned rounds = 0;
    int fail = 0;

    aead_aes_expand_key(rk, key, 16, &rounds);
    if (rounds != 10) { printf("rounds=%u (want 10) FAIL\n", rounds); fail=1; }

    aead_aes_encrypt_block_soft(out, pt, rk, rounds);
    if (memcmp(out, want, 16) != 0) {
        printf("ENCRYPT KAT FAIL: got ");
        for (int i = 0; i < 16; i++) printf("%02x", out[i]);
        printf(" want 69c4e0d86a7b0430d8cdb78070b4c55a\n");
        fail = 1;
    } else {
        printf("ENCRYPT KAT OK\n");
    }

    aead_aes_decrypt_block_soft(back, out, rk, rounds);
    if (memcmp(back, pt, 16) != 0) {
        printf("DECRYPT ROUND-TRIP FAIL\n");
        fail = 1;
    } else {
        printf("DECRYPT ROUND-TRIP OK\n");
    }

    return fail ? 1 : 0;
}

