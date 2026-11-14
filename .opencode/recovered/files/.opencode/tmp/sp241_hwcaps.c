#define _GNU_SOURCE
#include <sys/auxv.h>
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    unsigned long h = getauxval(AT_HWCAP);
    unsigned long h2 = getauxval(AT_HWCAP2);
    printf("HWCAP_sve=%ld HWCAP2_sve2=%ld\n", (long)((h >> 22) & 1uL),
           (long)((h2 >> 1) & 1uL));
    return 0;
}

