#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "aead/aead_cpu.h"

/* declared in src/core/aead_pq_internal.h via the test's own path */
extern void aead_pq_keccakf1600_x4_avx512vl(uint64_t s[4][25]);
extern void aead_pq_keccakf1600_x4_dispatch(uint64_t s[4][25]);
extern unsigned aead_pq_keccak_x4_backend(void);

int main(void) {
    uint64_t s[4][25];
    unsigned i, j;
    printf("backend tier = %u\n", aead_pq_keccak_x4_backend());
    printf("cpu avx2=%d avx512f=%d avx512vl=%d\n",
           aead_cpu_has(AEAD_CPU_AVX2) != 0,
           aead_cpu_has(AEAD_CPU_AVX512F) != 0,
           aead_cpu_has(AEAD_CPU_AVX512VL) != 0);
    for (i = 0; i < 4; i++)
        for (j = 0; j < 25; j++)
            s[i][j] = (uint64_t)i * 25 + j;
    printf("calling avx512vl kernel directly...\n");
    fflush(stdout);
    aead_pq_keccakf1600_x4_avx512vl(s);
    printf("avx512vl kernel returned, s[0][0]=%llu\n",
           (unsigned long long)s[0][0]);
    return 0;
}

