#include <stdio.h>
#include <stdint.h>
#define AEAD_CCM_MAX_BYTES_FOR_L(L) \
    ((~(uint64_t)0) >> (64u - 8u * (unsigned)(L)))
int main(void) {
    volatile unsigned L0 = 0;
    volatile unsigned L9 = 9;
    printf("L=2: %llu\n", (unsigned long long)AEAD_CCM_MAX_BYTES_FOR_L(2));
    printf("L=0: %llu\n", (unsigned long long)AEAD_CCM_MAX_BYTES_FOR_L(L0));
    printf("L=9: %llu\n", (unsigned long long)AEAD_CCM_MAX_BYTES_FOR_L(L9));
    return 0;
}

