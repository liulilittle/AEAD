#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "/mnt/f/AEAD/src/soft/sm4_soft.c"

int main(void) {
    uint8_t key[16] = {0x01,0x23,0x45,0x67,0x89,0xab,0xcd,0xef,
                       0xfe,0xdc,0xba,0x98,0x76,0x54,0x32,0x10};
    uint8_t pt[16]  = {0x01,0x23,0x45,0x67,0x89,0xab,0xcd,0xef,
                       0xfe,0xdc,0xba,0x98,0x76,0x54,0x32,0x10};
    uint8_t want[16] = {0x68,0x1e,0xdf,0x34,0xd2,0x06,0x96,0x5e,
                        0x86,0xb3,0xe9,0x4f,0x53,0x6e,0x42,0x46};
    uint8_t rk[128];
    uint8_t out[16];
    uint8_t back[16];
    int fail = 0;

    aead_sm4_expand_key(rk, key);
    aead_sm4_encrypt_block_soft(out, pt, rk);
    if (memcmp(out, want, 16) != 0) {
        printf("ENCRYPT KAT FAIL: got ");
        for (int i = 0; i < 16; i++) printf("%02x", out[i]);
        printf(" want 681edf34d206965e86b3e94f536e4246\n");
        fail = 1;
    } else {
        printf("ENCRYPT KAT OK\n");
    }

    aead_sm4_decrypt_block_soft(back, out, rk);
    if (memcmp(back, pt, 16) != 0) {
        printf("DECRYPT ROUND-TRIP FAIL\n");
        fail = 1;
    } else {
        printf("DECRYPT ROUND-TRIP OK\n");
    }

    return fail ? 1 : 0;
}

