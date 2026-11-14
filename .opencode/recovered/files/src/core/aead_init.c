






































    uint32_t state = aead_atomic_load_u32(&g_init_state);
    aead_status st;
    aead_backend best;

    if (state == AEAD_INIT_OK) {
        return AEAD_OK;
    }
    if (state == AEAD_INIT_FAIL) {
        return AEAD_ERR_INTERNAL;
    }

    if (aead_atomic_cas_u32(&g_init_state, AEAD_INIT_UNINIT, AEAD_INIT_BUSY)) {
        /* CPU detection is itself idempotent and thread-safe. */
        st = aead_cpu_init();
        if (st == AEAD_OK) {
            best = aead_backend_best();
            st = aead_backend_selftest(best);
        }
        if (st == AEAD_ERR_NOT_SUPPORTED) {
            /* A backend with no KAT table of its own is not a failure of the
             * library: SOFT is always present and always self-tested. */
            st = aead_backend_selftest(AEAD_BACKEND_SOFT);
        }
        if (st != AEAD_OK) {
            aead_atomic_store_u32(&g_init_state, AEAD_INIT_FAIL);
            return AEAD_ERR_INTERNAL;
        }
        aead_atomic_store_u32(&g_init_state, AEAD_INIT_OK);
        return AEAD_OK;
    }

    /* Another thread is initialising.  The window is bounded (CPUID plus one
     * AES block), so a spin on the published state is enough. */
    while (aead_atomic_load_u32(&g_init_state) == AEAD_INIT_BUSY) {
        /* nothing */
    }
    state = aead_atomic_load_u32(&g_init_state);
    return state == AEAD_INIT_OK ? AEAD_OK : AEAD_ERR_INTERNAL;
}

aead_status aead_selftest_all(void)
{
    static const aead_backend order[] = {
        AEAD_BACKEND_SOFT,
        AEAD_BACKEND_AESNI,
        AEAD_BACKEND_AVX2,
        AEAD_BACKEND_VAES,
        AEAD_BACKEND_AVX512,
        AEAD_BACKEND_GFNI,
        AEAD_BACKEND_NEON,
        AEAD_BACKEND_RISCV64,
        AEAD_BACKEND_PPC64LE,
        AEAD_BACKEND_S390X,
        AEAD_BACKEND_MIPS64,
        AEAD_BACKEND_LOONGARCH
    };
    size_t i;
    int ran = 0;

    for (i = 0u; i < sizeof(order) / sizeof(order[0]); i++) {
        aead_backend b = order[i];

        if (!aead_backend_compiled(b) || !aead_backend_available(b)) {
            continue;
        }
        ran = 1;
        if (aead_backend_selftest(b) != AEAD_OK) {
            return AEAD_ERR_INTERNAL;
        }
    }
    /* SOFT is compiled in and always available, so `ran` is always 1; the
     * guard keeps the function honest if that ever stops being true. */
    return ran != 0 ? AEAD_OK : AEAD_ERR_NOT_SUPPORTED;
}

/* ------------------------------------------------------------------ */
/* Algorithm registry                                                  */
/* ------------------------------------------------------------------ */

#define AEAD_ALG_FLAGS_COMMON \
    ((uint32_t)AEAD_ALG_AEAD | (uint32_t)AEAD_ALG_ONE_SHOT \
     | (uint32_t)AEAD_ALG_STREAMING | (uint32_t)AEAD_ALG_IN_PLACE)

#define AEAD_ALG_FLAGS_GCM \
    (AEAD_ALG_FLAGS_COMMON | (uint32_t)AEAD_ALG_VAR_TAG \
     | (uint32_t)AEAD_ALG_VAR_NONCE)

#define AEAD_ALG_FLAGS_CCM \
    (AEAD_ALG_FLAGS_COMMON | (uint32_t)AEAD_ALG_VAR_TAG \
