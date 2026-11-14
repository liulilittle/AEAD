#include <stdio.h>
#include <cpuid.h>
int main(void) {
    unsigned a=0,b=0,c=0,d=0;
    __cpuid_count(7,0,a,b,c,d);
    printf("leaf7.ebx avx2=%d avx512f=%d avx512vl=%d\n",
           !!(b&0x20u), !!(b&0x10000u), !!(b&0x80000000u));
    __cpuid_count(1,0,a,b,c,d);
    printf("leaf1.ecx avx=%d xsave=%d osxsave=%d\n",
           !!(c&0x10000000u), !!(c&0x08000000u), !!(c&0x08000000u));
    a=0; d=0;
    __asm__ volatile ("xgetbv" : "=a"(a), "=d"(d) : "c"(0));
    {
        unsigned long long xcr0 = ((unsigned long long)d << 32) | a;
        printf("xcr0=0x%llx opmask=%d zmm_hi256=%d hi16_zmm=%d\n",
               xcr0, !!(xcr0&0x20u), !!(xcr0&0x80u), !!(xcr0&0x800u));
    }
    return 0;
}

