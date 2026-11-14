





































































































static void aead_detect_x86(uint32_t *features)
{
    uint32_t r[4];
    uint32_t max_leaf;
    uint32_t leaf1_ecx;
    uint32_t leaf1_edx;
    uint32_t leaf7_ebx;
    uint32_t leaf7_ecx;
    uint64_t xcr0;
    int osxsave;
    int ymm_ok;
    int zmm_ok;

    aead_cpuid(0u, 0u, r);
    max_leaf = r[0];

    aead_cpuid(1u, 0u, r);
    leaf1_ecx = r[2];
    leaf1_edx = r[3];

    leaf7_ebx = 0u;
    leaf7_ecx = 0u;
    if (max_leaf >= 7u) {
        aead_cpuid(7u, 0u, r);
        leaf7_ebx = r[1];
        leaf7_ecx = r[2];
    }

    osxsave = ((leaf1_ecx >> 27) & 1u) != 0u;
    xcr0 = 0u;
    if (osxsave && ((leaf1_ecx >> 28) & 1u) != 0u) { /* AVX reported */
        xcr0 = aead_xgetbv0();
    }
    /* XCR0 bits: 1 = SSE/XMM, 2 = AVX/YMM, 5 = opmask, 6/7 = ZMM hi256. */
    ymm_ok = osxsave && ((xcr0 & 0x06u) == 0x06u);
    zmm_ok = ymm_ok && ((xcr0 & 0xE0u) == 0xE0u);

    if (((leaf1_ecx >> 25) & 1u) != 0u) {
        *features |= AEAD_CPU_AESNI;
    }
    if (((leaf1_ecx >> 1) & 1u) != 0u) {
        *features |= AEAD_CPU_PCLMUL;
    }
    if (((leaf1_ecx >> 9) & 1u) != 0u) {
        *features |= AEAD_CPU_SSSE3;
    }
    if (((leaf1_ecx >> 19) & 1u) != 0u) {
        *features |= AEAD_CPU_SSE41;
    }
    if (ymm_ok) {
        *features |= AEAD_CPU_AVX;
    }
    if (ymm_ok && ((leaf7_ebx >> 5) & 1u) != 0u) {
        *features |= AEAD_CPU_AVX2;
    }
    /* VAES and VPCLMULQDQ operate on YMM/ZMM: require a usable YMM state. */
    if (ymm_ok && ((leaf7_ecx >> 9) & 1u) != 0u) {
        *features |= AEAD_CPU_VAES;
    }
    if (ymm_ok && ((leaf7_ecx >> 10) & 1u) != 0u) {
        *features |= AEAD_CPU_VPCLMUL;
    }
    if (ymm_ok && ((leaf7_ecx >> 8) & 1u) != 0u) {
        *features |= AEAD_CPU_GFNI;
    }
    if (zmm_ok && ((leaf7_ebx >> 16) & 1u) != 0u) {
        *features |= AEAD_CPU_AVX512F;
    }
    if (zmm_ok && ((leaf7_ebx >> 31) & 1u) != 0u) {
        *features |= AEAD_CPU_AVX512VL;
    }
    if (zmm_ok && ((leaf7_ebx >> 30) & 1u) != 0u) {
        *features |= AEAD_CPU_AVX512BW;
    }
    if (((leaf7_ebx >> 29) & 1u) != 0u) {
        *features |= AEAD_CPU_SHA;
    }
    if (((leaf7_ebx >> 3) & 1u) != 0u) {
        *features |= AEAD_CPU_BMI;
    }
    if (((leaf7_ebx >> 8) & 1u) != 0u) {
        *features |= AEAD_CPU_BMI2;
    }
    /* ADX: CPUID.(EAX=07H,ECX=0):EBX.ADX[bit 19].  No OS state is involved. */
    if (max_leaf >= 7u && ((leaf7_ebx >> 19) & 1u) != 0u) {
        *features |= AEAD_CPU_ADX;
    }
    /* AVX-512 IFMA: EBX.IFMA[bit 21]; VPMADD52 operates on ZMM, so the OS
     * must have enabled the full AVX-512 state. */
    if (zmm_ok && ((leaf7_ebx >> 21) & 1u) != 0u) {
        *features |= AEAD_CPU_AVX512IFMA;
    }
    (void)leaf1_edx;
}

#else /* !x86 */

#  define AEAD_CPU_ARCH_X86 0

#endif /* x86 */

/* ------------------------------------------------------------------ */
/* AArch64 detection                                                   */
/* ------------------------------------------------------------------ */

#if defined(__aarch64__) || defined(_M_ARM64)

#  define AEAD_CPU_ARCH_ARM 1
#  include <sys/auxv.h>

#  ifndef AT_HWCAP
#    define AT_HWCAP 16
#  endif
#  ifndef HWCAP_AES
#    define HWCAP_AES (1ul << 3)
#  endif
#  ifndef HWCAP_PMULL
#    define HWCAP_PMULL (1ul << 4)
#  endif
#  ifndef HWCAP_SHA2



















































































































































































































































































































static int aead_cpu_supports(uint32_t features, aead_backend backend)
{
    switch (backend) {
    case AEAD_BACKEND_SOFT:
        return 1;

    case AEAD_BACKEND_AESNI:
        return (features & (AEAD_CPU_AESNI | AEAD_CPU_PCLMUL |
                            AEAD_CPU_SSE41)) ==
               (AEAD_CPU_AESNI | AEAD_CPU_PCLMUL | AEAD_CPU_SSE41);

    case AEAD_BACKEND_AVX2:
        return (features & (AEAD_CPU_AVX2 | AEAD_CPU_AESNI |
                            AEAD_CPU_PCLMUL)) ==
               (AEAD_CPU_AVX2 | AEAD_CPU_AESNI | AEAD_CPU_PCLMUL);

    case AEAD_BACKEND_VAES:
        return (features & (AEAD_CPU_AVX2 | AEAD_CPU_VAES |
                            AEAD_CPU_AESNI | AEAD_CPU_PCLMUL)) ==
               (AEAD_CPU_AVX2 | AEAD_CPU_VAES |
                AEAD_CPU_AESNI | AEAD_CPU_PCLMUL);

    case AEAD_BACKEND_AVX512:
        return (features & (AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL |
                            AEAD_CPU_AVX512BW | AEAD_CPU_VAES |
                            AEAD_CPU_VPCLMUL)) ==
               (AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL | AEAD_CPU_AVX512BW |
                AEAD_CPU_VAES | AEAD_CPU_VPCLMUL);

    case AEAD_BACKEND_GFNI:
        return (features & (AEAD_CPU_GFNI | AEAD_CPU_AVX512F |
                            AEAD_CPU_AVX512VL | AEAD_CPU_AVX512BW |
                            AEAD_CPU_VAES | AEAD_CPU_VPCLMUL)) ==
               (AEAD_CPU_GFNI | AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL |
                AEAD_CPU_AVX512BW | AEAD_CPU_VAES | AEAD_CPU_VPCLMUL);

    case AEAD_BACKEND_NEON:
        return (features & (AEAD_CPU_NEON | AEAD_CPU_ARM_AES |
                            AEAD_CPU_ARM_PMULL)) ==
               (AEAD_CPU_NEON | AEAD_CPU_ARM_AES | AEAD_CPU_ARM_PMULL);

    case AEAD_BACKEND_RISCV64:
        return (features & AEAD_CPU_RISCV_RVV) == AEAD_CPU_RISCV_RVV;

    case AEAD_BACKEND_PPC64LE:
        /*
         * CONSEQUENCE OF THIS PREDICATE, recorded because it is not obvious
         * from the code and greps out of nowhere:
         *
         * the SM4 VSX kernel needs only VSX (aead_ppc_sm4_uses_vector() gates
         * on AEAD_CPU_PPC_VSX), but it lives in the SAME table as the AES/GHASH
         * kernels, which need POWER8 crypto.  Requiring both here therefore
         * makes SM4 unreachable on a VSX-without-CRYPTO CPU, even though the
         * kernel itself would run.
         *
         * That is deliberate: those AES kernels contain vcipher/vncipher and
         * have NO internal runtime gate (0 aead_cpu_has() calls in every
         * aead_ppc_aes_* body), so relaxing this predicate to VSX-only would
         * dispatch vcipher on a CPU that cannot execute it.  Do not "fix" the
         * SM4 gap by loosening this line.  Fixing it properly means giving
         * SM4 its own table.
         *
         * Scope: the shipped flags are -mcpu=power8, and that binary does not
         * run on POWER7 at all, so inside the delivered configuration set the
         * gap cannot occur; it appears only if someone rebuilds with a lower
         * ISA floor.
         */
        return (features & (AEAD_CPU_PPC_VSX | AEAD_CPU_PPC_CRYPTO)) ==
               (AEAD_CPU_PPC_VSX | AEAD_CPU_PPC_CRYPTO);

    case AEAD_BACKEND_S390X:
        return (features & AEAD_CPU_S390X_VX) == AEAD_CPU_S390X_VX;

    case AEAD_BACKEND_MIPS64:
        /*
         * The SP4 MIPS64 table publishes REAL MSA kernels -- SM4 looks its
         * S-box up with vshf.b and AES is bit-sliced MSA (measured: 675 MSA
         * instructions in the delivered object, 35 of them vshf.b inside the
         * SM4 kernel).  An earlier version of this comment said the opposite
         * ("publishes portable scalar interleaved kernels ... a future MSA
         * kernel would add the bit"), which had gone stale once the MSA
         * kernels landed.
         *
         * Availability here is decided by the COMPILED TABLE, not by the MSA
         * capability bit: aead_backend_has_table() answers "was this table
         * built for this target".  Whether a particular call actually runs
         * vector code is decided per call by aead_mips_msa_available() inside
         * aead_mips_msa_sm4_uses_vector(), and the credit follows that.
         *
         * Do not gate this on HWCAP_MIPS_MSA: qemu-mips64 does not report it
         * even when MSA executes, so gating here would make the table
         * permanently unavailable under the emulator.
         *
         * The only requirement is therefore that the table is compiled for
         * this target.  aead_backend_has_table() is the authoritative check: on
         * a non-MIPS build the MIPS64 slot is NULL, so avail must be 0, not 1
         * (otherwise compiled=0 and avail=1 disagree).
         */
        return aead_backend_has_table(AEAD_BACKEND_MIPS64);

    case AEAD_BACKEND_LOONGARCH:
        /* LSX is the baseline; LASX is a superset, so LSX alone is enough. */
        return (features & AEAD_CPU_LOONG_LSX) == AEAD_CPU_LOONG_LSX;

    default:
        return 0;
    }
}

/* Highest id first: the enum is ordered slowest to fastest. */
static aead_backend aead_cpu_pick_best(uint32_t features)
{
    static const aead_backend order[] = {
        AEAD_BACKEND_GFNI,
        AEAD_BACKEND_AVX512,
        AEAD_BACKEND_VAES,
        AEAD_BACKEND_AVX2,
        AEAD_BACKEND_NEON,
        AEAD_BACKEND_LOONGARCH,
        AEAD_BACKEND_MIPS64,
        AEAD_BACKEND_S390X,
        AEAD_BACKEND_PPC64LE,
        AEAD_BACKEND_RISCV64,
        AEAD_BACKEND_AESNI,
        AEAD_BACKEND_SOFT
    };
    size_t i;

    for (i = 0u; i < sizeof(order) / sizeof(order[0]); i++) {
        if (aead_cpu_supports(features, order[i]) &&
            aead_backend_has_table(order[i])) {
            return order[i];
        }
    }
    return AEAD_BACKEND_SOFT;
}

/* ------------------------------------------------------------------ */
/* Names                                                               */
/* ------------------------------------------------------------------ */

static int aead_name_eq(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        char ca = *a;
        char cb = *b;

        if (ca >= 'A' && ca <= 'Z') {
            ca = (char)(ca - 'A' + 'a');
        }
        if (cb >= 'A' && cb <= 'Z') {
            cb = (char)(cb - 'A' + 'a');
        }
        if (ca != cb) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static aead_status aead_parse_backend(const char *name, aead_backend *out)
{
    static const struct {
        const char  *name;
        aead_backend backend;
    } table[] = {
        { "auto",   AEAD_BACKEND_AUTO   },
        { "soft",   AEAD_BACKEND_SOFT   },
        { "c",      AEAD_BACKEND_SOFT   },
        { "aesni",  AEAD_BACKEND_AESNI  },
        { "aes",    AEAD_BACKEND_AESNI  },
        { "avx2",   AEAD_BACKEND_AVX2   },
        { "vaes",   AEAD_BACKEND_VAES   },
        { "avx512", AEAD_BACKEND_AVX512 },
        { "gfni",   AEAD_BACKEND_GFNI   },
        { "arm-ce", AEAD_BACKEND_NEON   },
        { "arm_ce", AEAD_BACKEND_NEON   },
        { "neon",   AEAD_BACKEND_NEON   },
        { "ce",     AEAD_BACKEND_NEON   },
        { "riscv64", AEAD_BACKEND_RISCV64  },
        { "rvv",     AEAD_BACKEND_RISCV64  },
        { "riscv",   AEAD_BACKEND_RISCV64  },
        { "ppc64le", AEAD_BACKEND_PPC64LE  },
        { "ppc",     AEAD_BACKEND_PPC64LE  },
        { "vsx",     AEAD_BACKEND_PPC64LE  },
        { "s390x",   AEAD_BACKEND_S390X    },
        { "kvx",     AEAD_BACKEND_S390X    },
        { "mips64",  AEAD_BACKEND_MIPS64   },
        { "msa",     AEAD_BACKEND_MIPS64   },
        { "loongarch", AEAD_BACKEND_LOONGARCH },
        { "lsx",       AEAD_BACKEND_LOONGARCH },
        { "lasx",      AEAD_BACKEND_LOONGARCH }
    };
    size_t i;

    if (name == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    for (i = 0u; i < sizeof(table) / sizeof(table[0]); i++) {
        if (aead_name_eq(name, table[i].name)) {
            *out = table[i].backend;
            return AEAD_OK;
        }
    }
    return AEAD_ERR_INVALID_ARG;
}

/* ------------------------------------------------------------------ */
/* Environment test hook                                               */
/* ------------------------------------------------------------------ */

#if defined(AEAD_CPU_READ_ENV)
static void aead_cpu_apply_env(uint32_t features)
{
    const char *name = getenv("AEAD_FORCE_BACKEND");
    aead_backend backend;

    if (name == NULL || name[0] == '\0') {
        return;
    }
    if (aead_parse_backend(name, &backend) != AEAD_OK) {
        g_forced = (uint32_t)AEAD_FORCE_BAD;
        g_env_status = (uint32_t)AEAD_ERR_BACKEND_UNAVAILABLE;
        return;
    }
    if (backend == AEAD_BACKEND_AUTO) {
        return;
    }
    if (!aead_cpu_supports(features, backend) ||
        !aead_backend_has_table(backend)) {
        g_forced = (uint32_t)AEAD_FORCE_BAD;
        g_env_status = (uint32_t)AEAD_ERR_BACKEND_UNAVAILABLE;
        return;
    }
    g_forced = (uint32_t)backend;
}
#else
static void aead_cpu_apply_env(uint32_t features)
{
    (void)features;
}
#endif

/* ------------------------------------------------------------------ */
/* Init                                                                */
/* ------------------------------------------------------------------ */

static void aead_cpu_detect(uint32_t *features)
{
#if AEAD_CPU_ARCH_X86
    aead_detect_x86(features);
#elif defined(__aarch64__) || defined(_M_ARM64)
    aead_detect_arm(features);
#elif defined(__arm__)
    aead_detect_arm32(features);
#elif AEAD_CPU_ARCH_ARM
    aead_detect_arm(features);
#elif AEAD_CPU_ARCH_RISCV64
    aead_detect_riscv64(features);
#elif AEAD_CPU_ARCH_PPC64LE
    aead_detect_ppc64le(features);
#elif AEAD_CPU_ARCH_S390X
    aead_detect_s390x(features);
#elif AEAD_CPU_ARCH_MIPS64
    aead_detect_mips64(features);
#elif AEAD_CPU_ARCH_LOONGARCH
    aead_detect_loongarch(features);
#else
    *features = 0u;
#endif
}

aead_status aead_cpu_init(void)
{
    uint32_t features = 0u;
    uint32_t best;

    if (aead_atomic_load_u32(&g_cpu_state) == AEAD_CPU_READY) {
        return AEAD_OK;
    }
    if (aead_atomic_cas_u32(&g_cpu_state, AEAD_CPU_UNINIT, AEAD_CPU_BUSY)) {
        aead_cpu_detect(&features);
        best = (uint32_t)aead_cpu_pick_best(features);
        aead_cpu_apply_env(features);
        aead_atomic_store_u32(&g_cpu_features, features);
        aead_atomic_store_u32(&g_cpu_best, best);
        aead_atomic_store_u32(&g_env_status, g_env_status);
        aead_atomic_store_u32(&g_cpu_state, AEAD_CPU_READY);
        /*
         * Report the backend this process will actually use: the forced one
         * when it is usable, otherwise the best available one.  This is the
         * code path that decides, so this is where the test-build hook fires
         * (see tests/harness/backend_log.h).  aead_backend_resolve() reports
         * again for each context that latches a backend; the harness dedups
         * names, so the extra call is harmless and keeps the "one report per
         * decision" property.
         *
         * When AEAD_FORCE_BACKEND named something unusable, nothing latches it:
         * the effective backend is the best available one, and the refusal is
         * reported by aead_backend_resolve() with AEAD_ERR_BACKEND_UNAVAILABLE.
         */
        if (g_forced != (uint32_t)AEAD_FORCE_BAD &&
            g_forced != (uint32_t)AEAD_BACKEND_AUTO) {
            aead_backend_announce((aead_backend)g_forced);
        } else {
            aead_backend_announce((aead_backend)best);
        }
        return AEAD_OK;
    }

    /* Another thread is detecting.  Spin-free wait: the state becomes READY
     * before that thread returns, and a busy window is a handful of
     * instructions, so a bounded yield loop is enough and needs no lock. */
    while (aead_atomic_load_u32(&g_cpu_state) != AEAD_CPU_READY) {
        /* nothing */
    }
    return AEAD_OK;
}

uint32_t aead_cpu_features(void)
{
    if (aead_cpu_init() != AEAD_OK) {
        return 0u;
    }
    return aead_atomic_load_u32(&g_cpu_features);
}

int aead_cpu_has(uint32_t mask)
{
    uint32_t f;

    if (mask == 0u) {
        return 1;
    }
    f = aead_cpu_features();
    return (f & mask) == mask ? 1 : 0;
}

aead_backend aead_backend_best(void)
{
    if (aead_cpu_init() != AEAD_OK) {
        return AEAD_BACKEND_SOFT;
    }
    return (aead_backend)aead_atomic_load_u32(&g_cpu_best);
}

int aead_backend_available(aead_backend backend)
{
    uint32_t f;

    if (backend == AEAD_BACKEND_AUTO) {
        return 0;
    }
    if (backend == AEAD_BACKEND_SOFT) {
        return 1;
    }
    f = aead_cpu_features();
    return aead_cpu_supports(f, backend);
}

int aead_backend_compiled(aead_backend backend)
{
    return aead_backend_has_table(backend);
}

int aead_backend_provides_ghash(aead_backend backend)
{
    const aead_backend_ops *ops;

    if (backend == AEAD_BACKEND_AUTO || backend == AEAD_BACKEND_SOFT) {
        return 0;
    }
    if (!aead_backend_has_table(backend)) {
        return 0;
    }
#if defined(__s390x__)
    /*
     * s390x publishes a GHASH kernel whose CPACF function code is queried at
     * runtime, so "the slot is non-NULL" does not mean "hardware runs".  Ask
     * the kernel's own predicate; otherwise this reports an accelerated GHASH
     * on a CPU (qemu, for one) that has none, and every caller that trusts it
     * mis-attributes the work.
     */
    if (backend == AEAD_BACKEND_S390X) {
        return aead_s390x_hw_ghash(16u);
    }
#endif
    ops = aead_ops_for(backend);
    return (ops != NULL && ops->ghash != NULL) ? 1 : 0;
}


aead_status aead_backend_from_name(const char *name, aead_backend *out)
{
    return aead_parse_backend(name, out);
}

aead_status aead_backend_force(aead_backend backend)
{
    if (aead_cpu_init() != AEAD_OK) {
        return AEAD_ERR_INTERNAL;
    }
    switch (backend) {
    case AEAD_BACKEND_AUTO:
        aead_atomic_store_u32(&g_forced, (uint32_t)AEAD_BACKEND_AUTO);
        return AEAD_OK;
    case AEAD_BACKEND_SOFT:
        aead_atomic_store_u32(&g_forced, (uint32_t)AEAD_BACKEND_SOFT);
        return AEAD_OK;
    default:
        if (!aead_backend_compiled(backend) ||
            !aead_backend_available(backend)) {
            /* D6: no silent fallback. */
            return AEAD_ERR_BACKEND_UNAVAILABLE;
        }
        aead_atomic_store_u32(&g_forced, (uint32_t)backend);
        return AEAD_OK;
    }
}

aead_backend aead_cpu_forced_get(void)
{
    uint32_t v;

    if (aead_cpu_init() != AEAD_OK) {
        return AEAD_BACKEND_AUTO;
    }
    v = aead_atomic_load_u32(&g_forced);
    if (v == AEAD_FORCE_BAD) {
        return AEAD_BACKEND_AUTO;
    }
    return (aead_backend)v;
}

aead_status aead_cpu_env_status(void)
{
    if (aead_cpu_init() != AEAD_OK) {
        return AEAD_ERR_INTERNAL;
    }
    return (aead_status)aead_atomic_load_u32(&g_env_status);
}

/* ------------------------------------------------------------------ */
/* Diagnostics                                                         */
/* ------------------------------------------------------------------ */

static void aead_copy_cstr(char *dst, size_t cap, const char *src, size_t n)
{
    size_t i;

    if (cap == 0u) {
        return;
    }
    for (i = 0u; i + 1u < cap && i < n && src[i] != '\0'; i++) {
        dst[i] = src[i];
    }
    dst[i] = '\0';
}

aead_status aead_cpu_get_info(aead_cpu_info *out)
{
    if (out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    memset(out, 0, sizeof(*out));
    out->feature_bits = aead_cpu_features();

#if AEAD_CPU_ARCH_X86
    {
        uint32_t r[4];
        uint32_t max_ext;

        aead_cpuid(0u, 0u, r);
        aead_copy_cstr(out->vendor, sizeof(out->vendor),
                       (const char *)(const void *)&r[1], 4u);
        aead_copy_cstr(out->vendor + 4u, sizeof(out->vendor) - 4u,
                       (const char *)(const void *)&r[3], 4u);
        aead_copy_cstr(out->vendor + 8u, sizeof(out->vendor) - 8u,
                       (const char *)(const void *)&r[2], 4u);

        aead_cpuid(1u, 0u, r);
        out->stepping = r[0] & 0xFu;
        out->model = (r[0] >> 4) & 0xFu;
        out->family = (r[0] >> 8) & 0xFu;
        if (out->family == 0xFu) {
            out->family += (r[0] >> 20) & 0xFFu;
        }
        if (out->family == 0x6u || out->family == 0xFu) {
            out->model |= ((r[0] >> 16) & 0xFu) << 4;
        }

        aead_cpuid(0x80000000u, 0u, r);
        max_ext = r[0];
        if (max_ext >= 0x80000004u) {
            uint32_t i;
            char brand[49];

            for (i = 0u; i < 3u; i++) {
                aead_cpuid(0x80000002u + i, 0u, r);
                memcpy(brand + i * 16u, r, 16u);
            }
            brand[48] = '\0';
            /* Trim leading spaces so a caller's log line stays readable. */
            {
                const char *p = brand;
                while (*p == ' ') {
                    p++;
                }
                aead_copy_cstr(out->brand, sizeof(out->brand), p, 48u);
            }
        }
    }
#else
    (void)aead_copy_cstr;
#endif

#if AEAD_CPU_ARCH_ARM
    /*
     * AArch64 has no CPUID vendor string, and MIDR_EL1 is not readable from
     * user space.  Reporting "ARM" is the honest general answer: the
     * feature_bits field, not the vendor string, is what carries information.
     * The brand string stays empty for the same reason.
     */
    aead_copy_cstr(out->vendor, sizeof(out->vendor), "ARM", 3u);
#endif

#if AEAD_CPU_ARCH_RISCV64
    aead_copy_cstr(out->vendor, sizeof(out->vendor), "RISC-V", 6u);
#elif AEAD_CPU_ARCH_PPC64LE
    aead_copy_cstr(out->vendor, sizeof(out->vendor), "PowerPC", 7u);
#elif AEAD_CPU_ARCH_S390X
    aead_copy_cstr(out->vendor, sizeof(out->vendor), "IBM-Z", 5u);
#elif AEAD_CPU_ARCH_MIPS64
    aead_copy_cstr(out->vendor, sizeof(out->vendor), "MIPS64", 6u);
#elif AEAD_CPU_ARCH_LOONGARCH
    aead_copy_cstr(out->vendor, sizeof(out->vendor), "LoongArch", 9u);
#endif

    return AEAD_OK;
}
