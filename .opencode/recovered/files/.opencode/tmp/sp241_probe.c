#define _GNU_SOURCE
#include <sys/auxv.h>
#include <stdio.h>
#include <stdint.h>

int main(void)
{
    unsigned long h = getauxval(AT_HWCAP);
    unsigned long h2 = getauxval(AT_HWCAP2);
    printf("HWCAP_SVE=%lu HWCAP2_SVE2=%lu\n",
           (unsigned long)((h >> 22) & 1),
           (unsigned long)((h2 >> 1) & 1));
    return 0;
}

