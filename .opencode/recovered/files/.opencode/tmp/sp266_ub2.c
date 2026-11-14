#include <stdio.h>
#include <stdint.h>
#define AEAD_CCM_MAX_BYTES_FOR_L(L) \
    (((unsigned)(L) >= 2u && (unsigned)(L) <= 8u) \
         ? ((~(uint64_t)0) >> (64u - 8u * (unsigned)(L))) \
         : (~(uint64_t)0))
int main(void) {
    for (unsigned L = 0; L <= 10; L++) {
        printf("L=%u: %llu\n", L, (unsigned long long)AEAD_CCM_MAX_BYTES_FOR_L(L));
    }
    return 0;
}

