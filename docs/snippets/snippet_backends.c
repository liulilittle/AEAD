/*
 * snippet_backends.c -- CPU introspection and backend forcing.
 *
 * Shows: the feature mask, the best backend, and how to force SOFT for a
 * deterministic build.  There is no silent fallback: forcing a backend the CPU
 * cannot run returns AEAD_ERR_BACKEND_UNAVAILABLE.
 */
#include <aead/aead.h>

#include <stdio.h>
#include <string.h>

int main(void)
{
    aead_cpu_info info;
    aead_backend best;
    aead_status st;

    /* Optional: pay the CPUID cost at a deterministic point. */
    st = aead_init();
    if (st != AEAD_OK) {
        fprintf(stderr, "aead_init: %s\n", aead_status_str(st));
        return 1;
    }

    printf("features: 0x%08x\n", (unsigned)aead_cpu_features());
    best = aead_backend_best();
    printf("best backend: %s\n", aead_backend_name(best));

    if (aead_cpu_get_info(&info) == AEAD_OK) {
        printf("cpu: %s (%s), family %u model %u stepping %u\n", info.vendor,
               info.brand, (unsigned)info.family, (unsigned)info.model,
               (unsigned)info.stepping);
    }

    printf("AES-NI  %s\n", aead_cpu_has(AEAD_CPU_AESNI) ? "yes" : "no");
    printf("PCLMUL  %s\n", aead_cpu_has(AEAD_CPU_PCLMUL) ? "yes" : "no");
    printf("AVX2    %s\n", aead_cpu_has(AEAD_CPU_AVX2) ? "yes" : "no");
    printf("VAES    %s\n", aead_cpu_has(AEAD_CPU_VAES) ? "yes" : "no");
    printf("GFNI    %s\n", aead_cpu_has(AEAD_CPU_GFNI) ? "yes" : "no");

    /* Prove the best backend's own KATs pass on this CPU. */
    st = aead_backend_selftest(best);
    printf("selftest(%s): %s\n", aead_backend_name(best), aead_status_str(st));

    /* Force the portable backend for everything created from now on. */
    st = aead_backend_force(AEAD_BACKEND_SOFT);
    if (st != AEAD_OK) {
        fprintf(stderr, "force(soft): %s\n", aead_status_str(st));
        return 1;
    }
    {
        uint8_t kb[16];
        aead_key k;
        memset(kb, 0x11, sizeof(kb));
        if (aead_key_init(&k, AEAD_CIPHER_AES_128, kb, sizeof(kb)) != AEAD_OK) {
            return 1;
        }
        printf("forced key latched: %s\n",
               aead_backend_name(aead_key_backend(&k)));
        aead_key_clear(&k);
    }

    /* Clear the override. */
    aead_backend_force(AEAD_BACKEND_AUTO);
    printf("override cleared: %s\n",
           aead_backend_name(aead_backend_forced()));
    return 0;
}
