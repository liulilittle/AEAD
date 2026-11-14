#include <stdio.h>
#include <stdint.h>
#include "aead/aead_cpu.h"
extern unsigned aead_pq_keccak_x4_backend(void);
int main(void) {
    printf("cpu avx2=%d avx512f=%d avx512vl=%d | x4 tier=%u\n",
           aead_cpu_has(AEAD_CPU_AVX2) != 0,
           aead_cpu_has(AEAD_CPU_AVX512F) != 0,
           aead_cpu_has(AEAD_CPU_AVX512VL) != 0,
           aead_pq_keccak_x4_backend());
    return 0;
}

