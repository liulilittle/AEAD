

































































































































































































































































































































































    aead_backend_note_use(hw ? AEAD_BACKEND_NEON : AEAD_BACKEND_SOFT);
}

static void neon_count_ghash(uint8_t acc[16], const uint8_t *h,
                             const uint8_t *data, size_t len)
{
    /*
     * ghash_pmull.c has its own runtime gate and falls back to the portable
     * kernel when NEON|PMULL is absent.  Crediting NEON unconditionally was the
     * same defect as D-176, found by the same audit one slot over (O-1).
     *
     * It is unreachable through the dispatcher today -- a key can only latch
     * NEON when PMULL is present (aead_cpu.c) -- but "unreachable today" is
     * exactly the assumption that turned D-176 into a live bug, so the credit
     * asks the same predicate the kernel does.
     */
    int hw = (aead_cpu_has(AEAD_CPU_NEON | AEAD_CPU_ARM_PMULL) != 0);

    aead_neon_ops.ghash(acc, h, data, len);
    aead_backend_note_use(hw ? AEAD_BACKEND_NEON : AEAD_BACKEND_SOFT);
}

/*
 * The two appended slots.  The NEON table leaves them NULL (no NEON ChaCha20 /
 * Poly1305 kernel yet), so a NULL there means "this backend does not accelerate
 * the primitive" and the caller falls back to the portable kernel.  The counted
 * table must therefore preserve NULL rather than wrap it, otherwise the shim
 * would call through a NULL pointer.
 */
static void neon_count_chacha20_xor(uint8_t *out, const uint8_t *in, size_t len,





















































































                                         size_t nblocks, const uint8_t *rk,
                                         unsigned rounds)
{
    size_t done = aead_neon_ops.camellia_blocks(out, in, nblocks, rk, rounds);

    aead_backend_note_use(done != 0u ? AEAD_BACKEND_NEON : AEAD_BACKEND_SOFT);
    return done;
}

static size_t neon_count_seed_blocks(uint8_t *out, const uint8_t *in,
                                     size_t nblocks, const uint32_t *rk,
                                     unsigned rounds)
{
    size_t done = aead_neon_ops.seed_blocks(out, in, nblocks, rk, rounds);

    aead_backend_note_use(done != 0u ? AEAD_BACKEND_NEON : AEAD_BACKEND_SOFT);
    return done;
}

static const aead_backend_ops aead_neon_counted_ops = {
    neon_count_aes_encrypt_block,
    neon_count_aes_decrypt_block,
    neon_count_aes_ctr,
    neon_count_aes_cbc_encrypt,
    neon_count_aes_cbc_decrypt,
    neon_count_sm4_encrypt_block,
    neon_count_sm4_decrypt_block,
    neon_count_sm4_ctr,
    neon_count_ghash,
    neon_count_chacha20_xor,
    neon_count_poly1305,
    /* gcm_fused: interleaved CTR+PMULL over 512-byte groups (gcm_ce.c). */
    neon_count_gcm_fused,
    /* xts_bulk: eight-block NEON XTS (xts_ce.c). */
    neon_count_xts_bulk,
    /* aria_blocks: AES-CE S-box bytesliced (aria_neon.c). */
    neon_count_aria_blocks,
    /* camellia_blocks: AES-CE S-box bytesliced (camellia_neon.c). */
    neon_count_camellia_blocks,
    /* des_blocks / des_ede3_blocks: not provided by the NEON table. */
    NULL,
    NULL,
    /* seed_blocks: AES-CE S-box bytesliced (seed_neon.c). */
    neon_count_seed_blocks,
    /* aes_*_blocks / sm4_*_blocks: no NEON bulk-ECB kernel yet; NULL keeps the
     * counted table a faithful copy of aead_neon_ops. */
    NULL,
    NULL,
    NULL,
    NULL
};

#    define AEAD_NEON_TABLE &aead_neon_counted_ops
#  else
#    define AEAD_NEON_TABLE &aead_neon_ops
#  endif
#else
#  define AEAD_NEON_TABLE NULL
#endif

/*
 * SP4 new-ISA backends (src/sp4).  Each table is published only when its
 * architecture is compiled in; the id is then selectable only when
 * aead_cpu.c also confirms the runtime capability (see aead_cpu_supports()).
 */
#if defined(AEAD_ARCH_RISCV64)
extern const aead_backend_ops aead_riscv64_ops;
#  define AEAD_RISCV64_TABLE &aead_riscv64_ops
#else
#  define AEAD_RISCV64_TABLE NULL
#endif

#if defined(AEAD_ARCH_PPC64LE)
extern const aead_backend_ops aead_ppc64le_ops;
#  define AEAD_PPC64LE_TABLE &aead_ppc64le_ops
#else
#  define AEAD_PPC64LE_TABLE NULL
#endif

#if defined(AEAD_ARCH_S390X)
extern const aead_backend_ops aead_s390x_ops;
#  define AEAD_S390X_TABLE &aead_s390x_ops
#else
#  define AEAD_S390X_TABLE NULL
#endif

#if defined(AEAD_ARCH_MIPS64)
extern const aead_backend_ops aead_mips64_ops;
#  define AEAD_MIPS64_TABLE &aead_mips64_ops
#else
#  define AEAD_MIPS64_TABLE NULL
#endif

#if defined(AEAD_ARCH_LOONGARCH64)
extern const aead_backend_ops aead_loongarch_ops;
#  define AEAD_LOONGARCH_TABLE &aead_loongarch_ops
#else
#  define AEAD_LOONGARCH_TABLE NULL
#endif

/* Number of entries in the backend table; AEAD_BACKEND_POISON is 0xFF and is
 * deliberately outside it. */
#define AEAD_BACKEND_TABLE_LEN ((size_t)AEAD_BACKEND_COUNT)

static const aead_backend_ops *const g_backend_tables[AEAD_BACKEND_TABLE_LEN] = {
    &aead_soft_ops,   /* AUTO: never used for a latch; soft keeps it non-NULL */
    &aead_soft_ops,   /* SOFT    */
#if defined(AEAD_ARCH_X86_64)
    &aead_aesni_ops,  /* AESNI   */
    &aead_avx2_ops,   /* AVX2    */
    &aead_vaes_ops,   /* VAES    */
    &aead_avx512_ops, /* AVX512  */
    &aead_gfni_ops,   /* GFNI    */
#else
    NULL,             /* AESNI   -- x86-64 only */
    NULL,             /* AVX2    */
    NULL,             /* VAES    */
    NULL,             /* AVX512  */
    NULL,             /* GFNI    */
#endif
    AEAD_NEON_TABLE,  /* NEON    -- src/arm (AES CE + PMULL + SM4E) */
    AEAD_RISCV64_TABLE,  /* RISCV64  -- src/sp4 (Zkn AES/SM4, gated)    */
    AEAD_PPC64LE_TABLE,  /* PPC64LE  -- src/sp4 (hardware AES + VSX)    */
    AEAD_S390X_TABLE,    /* S390X    -- src/sp4 (CPACF, gated)          */
    AEAD_MIPS64_TABLE,   /* MIPS64   -- src/sp4 (bitsliced MSA, gated)  */
    AEAD_LOONGARCH_TABLE /* LOONGARCH-- src/sp4 (LSX AES, gated)        */
};

int aead_backend_has_table(aead_backend backend)
{
    unsigned id = (unsigned)backend;

    if (id >= (unsigned)AEAD_BACKEND_TABLE_LEN) {
        return 0;
    }
    return g_backend_tables[id] != NULL ? 1 : 0;
}

const aead_backend_ops *aead_ops_for(aead_backend backend)
{
    unsigned id = (unsigned)backend;

    if (id >= (unsigned)AEAD_BACKEND_TABLE_LEN ||
        g_backend_tables[id] == NULL) {
        /* Requested backend is not in this build, or is AUTO: SOFT is always
         * usable, so this is a real table and not a fallback-with-surprise. */
        return &aead_soft_ops;
    }
    return g_backend_tables[id];
}

/* ------------------------------------------------------------------ */
/* Backend selection for a new context                                 */
/* ------------------------------------------------------------------ */

/*
 * Resolves the backend a new context should latch.
 *
 *   requested == AEAD_BACKEND_AUTO   use the global force, else the best.
 *   requested concrete               honour it only when usable; the caller
 *                                    gets BACKEND_UNAVAILABLE otherwise.
 *
 * `AEAD_FORCE_BACKEND` (test builds only) is applied inside aead_cpu_init(), so
 * a build without AEAD_TESTING never reads the environment.
 */
aead_status aead_backend_resolve(aead_backend requested, aead_backend *out)
{
    aead_status env_st;
    aead_backend forced;
    aead_backend chosen;

    if (out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (aead_cpu_init() != AEAD_OK) {
        return AEAD_ERR_INTERNAL;
    }

    /*
     * Test hook (aead_cpu.h): while the poison backend is armed, every context
     * created afterwards latches it, so the next public operation fails with
     * AEAD_ERR_INTERNAL on the dispatch path.  The id is outside
     * [0, AEAD_BACKEND_COUNT), so aead_ops_for() still returns a real table
     * (SOFT) and nothing here can call a NULL kernel; the failure comes from
     * the poison check every new entry point performs before dispatching.
     * The hook is inert unless aead_backend_force_poison() succeeded, which in
     * turn requires AEAD_ENABLE_TEST_HOOKS.
     */
    if (aead_backend_poison_armed() != 0) {
        *out = (aead_backend)AEAD_POISON_BACKEND_ID;
        aead_backend_announce(*out);
        return AEAD_OK;
    }

    env_st = aead_cpu_env_status();
    if (env_st != AEAD_OK) {
        /* The environment named a backend this CPU or build cannot run.  Fail
         * loudly instead of quietly using something else. */
        return AEAD_ERR_BACKEND_UNAVAILABLE;
    }

    forced = aead_backend_forced();

    if (requested != AEAD_BACKEND_AUTO) {
        if (!aead_backend_compiled(requested)) {
            return AEAD_ERR_NOT_SUPPORTED;
        }
        if (!aead_backend_available(requested)) {
            return AEAD_ERR_BACKEND_UNAVAILABLE;
        }
        if (forced != AEAD_BACKEND_AUTO && forced != requested) {
            return AEAD_ERR_BACKEND_UNAVAILABLE;
        }
        *out = requested;
        aead_backend_announce(requested);
        return AEAD_OK;
    }

    if (forced != AEAD_BACKEND_AUTO) {
        if (!aead_backend_compiled(forced)) {
            return AEAD_ERR_NOT_SUPPORTED;
        }
        if (!aead_backend_available(forced)) {
            return AEAD_ERR_BACKEND_UNAVAILABLE;
        }
        *out = forced;
        aead_backend_announce(forced);
        return AEAD_OK;
    }

    chosen = aead_backend_best();
    if (chosen == AEAD_BACKEND_AUTO) {
        chosen = AEAD_BACKEND_SOFT;
    }
    if (!aead_backend_compiled(chosen)) {
        chosen = AEAD_BACKEND_SOFT;
    }
    *out = chosen;
    aead_backend_announce(chosen);
    return AEAD_OK;
}

void aead_backend_announce(aead_backend backend)
{
    /*
     * In a shipped build AEAD_BACKEND_REPORT expands to ((void)0) and the
     * report channel does not exist, so `backend` would otherwise be an unused
     * parameter and break the -Werror build of the default configuration
     * (AEAD_BUILD_TESTS=OFF).  Keeping the discard here rather than inside the
     * macro keeps the test build's use of the argument visible.
     */
    (void)backend;
    AEAD_BACKEND_REPORT(aead_backend_name(backend));
}
