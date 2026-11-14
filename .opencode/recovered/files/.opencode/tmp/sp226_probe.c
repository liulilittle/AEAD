#include <aead/aead_cpu.h>
#include <stdio.h>

int main(void)
{
    static const aead_backend list[] = {
        AEAD_BACKEND_GFNI, AEAD_BACKEND_AVX512, AEAD_BACKEND_VAES,
        AEAD_BACKEND_AVX2, AEAD_BACKEND_NEON, AEAD_BACKEND_LOONGARCH,
        AEAD_BACKEND_MIPS64, AEAD_BACKEND_S390X, AEAD_BACKEND_PPC64LE,
        AEAD_BACKEND_RISCV64, AEAD_BACKEND_AESNI, AEAD_BACKEND_SOFT
    };
    aead_backend best;
    size_t i;

    if (aead_cpu_init() != AEAD_OK) {
        printf("cpu_init: FAILED\n");
        return 1;
    }
    best = aead_backend_best();
    printf("BEST=%s\n", aead_backend_name(best));
    for (i = 0; i < sizeof(list) / sizeof(list[0]); i++) {
        printf("  %-12s compiled=%d avail=%d\n",
               aead_backend_name(list[i]),
               aead_backend_compiled(list[i]),
               aead_backend_available(list[i]));
    }
    return 0;
}

