


































































































             * answer.  The assertion is therefore "supported implies the ISA
             * is present", which is what protects against a SIGILL, not
             * "auto picks it". */
            AEAD_CHECK(alg == AEAD_DIGEST_SHA256);
#if defined(AEAD_ARCH_PPC64LE)
            AEAD_CHECK(aead_cpu_has(AEAD_CPU_PPC_CRYPTO) != 0);
#endif
            break;
        case AEAD_DIGEST_IMPL_S390X_KIMD:
            /* s390x CPACF KIMD.  KIMD reports its function codes at run time;
             * the dispatcher must not claim the tier unless the matching code
             * is actually advertised -- fc=2 for SHA-256, fc=3 for SHA-512.
             * Without this assertion the case was decorative: a mutant that
             * made impl_supported() return 1 unconditionally still passed the
             * whole suite.
             *
             * SHA-512 is asserted separately because the two codes are
             * independent bits in the query mask.  qemu's -cpu max advertises
             * fc=3 but NOT fc=2, which is exactly how the missing SHA-512
             * wiring stayed invisible (discover D-287). */
            AEAD_CHECK(alg == AEAD_DIGEST_SHA256 || alg == AEAD_DIGEST_SHA384
                       || alg == AEAD_DIGEST_SHA512
                       || alg == AEAD_DIGEST_SHA512_224
                       || alg == AEAD_DIGEST_SHA512_256);
#if defined(AEAD_ARCH_S390X)
            if (alg == AEAD_DIGEST_SHA256) {
                AEAD_CHECK(aead_s390x_cpacf_caps()
                               & AEAD_S390X_CAP_KIMD_SHA256);
            } else {
                /* Every SHA-512-family member rides function code 3. */
                AEAD_CHECK(aead_s390x_cpacf_caps()
                               & AEAD_S390X_CAP_KIMD_SHA512);
            }
#endif
            break;
        case AEAD_DIGEST_IMPL_RISCV_ZKN:
            /* RISC-V Zknh (riscv64_zkn.c).  Covers SHA-256 and the SHA-512
             * family (all four ride Zknh's four sha512* opcodes), and only when
             * the CPU reports the Zknh (SHA-2) sub-extension -- the
             * instructions trap rather than emulate, so this assertion is what
             * protects against a SIGILL, not a preference. */
            AEAD_CHECK(alg == AEAD_DIGEST_SHA256 || alg == AEAD_DIGEST_SHA384
                       || alg == AEAD_DIGEST_SHA512
                       || alg == AEAD_DIGEST_SHA512_224
                       || alg == AEAD_DIGEST_SHA512_256);
#if defined(AEAD_ARCH_RISCV64)
            AEAD_CHECK(((unsigned)aead_riscv_zkn_available()
                        & AEAD_RV_ZKNH) != 0u);
#endif
            break;
        case AEAD_DIGEST_IMPL_MD5_AVX2:
            /* x86 AVX2 MD5 tier (md5_avx2.c).  MD5 only, and only where the
             * dispatcher's own run-time check passes. */
            AEAD_CHECK(alg == AEAD_DIGEST_MD5);
#if defined(AEAD_ARCH_X86_64)
            AEAD_CHECK(aead_cpu_has(AEAD_CPU_AVX2) != 0);
#endif
            break;
        case AEAD_DIGEST_IMPL_AVX512:
            AEAD_CHECK(alg == AEAD_DIGEST_SHA3_224
                       || alg == AEAD_DIGEST_SHA3_256
                       || alg == AEAD_DIGEST_SHA3_384
                       || alg == AEAD_DIGEST_SHA3_512
                       || alg == AEAD_DIGEST_SHAKE128
                       || alg == AEAD_DIGEST_SHAKE256);
            AEAD_CHECK(aead_cpu_has(AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL
                                    | AEAD_CPU_AVX512BW) != 0);
            break;
        case AEAD_DIGEST_IMPL_BMI:
            AEAD_CHECK(alg == AEAD_DIGEST_SHA3_224
                       || alg == AEAD_DIGEST_SHA3_256
                       || alg == AEAD_DIGEST_SHA3_384
                       || alg == AEAD_DIGEST_SHA3_512
                       || alg == AEAD_DIGEST_SHAKE128
                       || alg == AEAD_DIGEST_SHAKE256);
            AEAD_CHECK(aead_cpu_has(AEAD_CPU_BMI) != 0);
            break;
        case AEAD_DIGEST_IMPL_ARMCE:
            /* AArch64 Crypto Extensions.  Three SEPARATE HWCAP bits are
             * involved and a CPU may advertise any subset of them, so each
             * family is checked against its own probe rather than against a
             * single "has crypto" flag:
             *   HWCAP_SHA2   -> SHA-1/SHA-224/SHA-256
             *   HWCAP_SHA512 -> SHA-384/SHA-512/...
             *   HWCAP_SHA3   -> SHA3-* and SHAKE (eor3/xar/rax1/bcax)
             *   HWCAP_SM3    -> SM3 (sm3partw1/2) -- FEAT_SM4, not FEAT_SHA3
             * Before this was written the case only listed the SHA-2/SHA-512
             * families, so the newly wired SHA-3 and SM3 tiers would have made
             * the suite fail on any CPU that has them (found while wiring
             * discover D-283). */
            AEAD_CHECK(alg == AEAD_DIGEST_SHA1 || alg == AEAD_DIGEST_SHA224
                       || alg == AEAD_DIGEST_SHA256
                       || alg == AEAD_DIGEST_SHA384 || alg == AEAD_DIGEST_SHA512
                       || alg == AEAD_DIGEST_SHA512_224
                       || alg == AEAD_DIGEST_SHA512_256
                       || alg == AEAD_DIGEST_SHA3_224
                       || alg == AEAD_DIGEST_SHA3_256
                       || alg == AEAD_DIGEST_SHA3_384
                       || alg == AEAD_DIGEST_SHA3_512
                       || alg == AEAD_DIGEST_SHAKE128
                       || alg == AEAD_DIGEST_SHAKE256
                       || alg == AEAD_DIGEST_SM3);
#if defined(AEAD_ARCH_ARM64)
            switch (alg) {
            case AEAD_DIGEST_SHA1:
            case AEAD_DIGEST_SHA224:
            case AEAD_DIGEST_SHA256:
                AEAD_CHECK(aead_arm_has_sha2() != 0);
                break;
            case AEAD_DIGEST_SHA384:
            case AEAD_DIGEST_SHA512:
            case AEAD_DIGEST_SHA512_224:
            case AEAD_DIGEST_SHA512_256:
                AEAD_CHECK(aead_arm_has_sha512() != 0);
                break;
            case AEAD_DIGEST_SHA3_224:
            case AEAD_DIGEST_SHA3_256:
            case AEAD_DIGEST_SHA3_384:
            case AEAD_DIGEST_SHA3_512:
            case AEAD_DIGEST_SHAKE128:
            case AEAD_DIGEST_SHAKE256:
                AEAD_CHECK(aead_arm_sha3_available() != 0);
                break;
            case AEAD_DIGEST_SM3:
                AEAD_CHECK(aead_arm_sm3_available() != 0);
                break;
            default:
                AEAD_CHECK_MSG(0, "ARMCE selected for a non-CE algorithm");
                break;
            }
#endif
            break;
        default:
            AEAD_CHECK_MSG(0, "unknown implementation id");
            break;
        }
    }
}

/*
 * Auto-selection liveness, in a process with NO override.
 *
 * Every digest_gate_* CTest sets AEAD_DIGEST_BACKEND=<tier>, so
 * aead_digest_pick_impl() returns early on the override branch.  That made the
 * gate's own "auto must pick this tier" assertion vacuous: deleting the SHA-NI
 * branch from aead_digest_best_impl() left all 96 tests green while auto
 * silently fell back to soft (audit finding A-7, a ~3x throughput regression
 * with no correctness symptom).
 *
 * This case runs inside the digest_dispatch CTest, which sets no override, and
 * asserts the positive direction: if the CPU advertises the ISA, auto must
 * select the accelerated tier.  It is registered as an ordinary AEAD_TEST, so
 * it cannot be forgotten like a hand-run probe.
 */
#if defined(AEAD_ARCH_X86_64)
AEAD_TEST(digest_auto_selection_liveness)
{
    /*
     * Skip when an override is in force, do not fail.
     *
     * aead_digest_override() reads TWO variables -- AEAD_DIGEST_BACKEND, then
     * AEAD_FORCE_BACKEND as a fallback -- and the project's own qemu matrix
     * drives every case through AEAD_FORCE_BACKEND (scripts/qemu-matrix.sh sets
     * it per case, BACKENDS_CSV defaults to "soft,auto").  Guarding on only the
     * first name meant this test still ran under the matrix and asserted
     * "auto must pick shani/avx2" while auto was pinned to soft, turning four
     * x86 matrix cases red for a reason that is not a defect.
     *
     * Skipping is the correct behaviour rather than failing: with the backend
     * pinned, this process cannot observe auto selection at all, so there is
     * nothing here to measure.  Both names must be checked, because checking
     * one is exactly the bug this comment documents.
     */
    /*
     * Ask the RESOLVER, not the environment.  Checking getenv() alone was
     * wrong in the other direction: the qemu matrix passes
     * AEAD_FORCE_BACKEND=auto for its "auto" rows, which the resolver maps to
     * valid == 0 -- nothing is pinned, auto selection IS observable -- yet a
     * getenv() test skipped those rows too, so the matrix's auto pass checked
     * nothing (audit B, D-2).  aead_digest_override() is the single source of
     * truth for "is a tier pinned", so use its answer.
     */
    {
        int pinned_valid = 0;
        (void)aead_digest_override(&pinned_valid);
        if (pinned_valid != 0) {
            printf("auto-selection liveness: skipped "
                   "(a backend is pinned in this process)\n");
            return;
        }
    }

    if (aead_cpu_has(AEAD_CPU_SHA) != 0) {
        AEAD_CHECK_EQ_U64(aead_digest_pick_impl(AEAD_DIGEST_SHA256),
                          AEAD_DIGEST_IMPL_SHANI);
    }
    if (aead_cpu_has(AEAD_CPU_AVX2) != 0) {
        AEAD_CHECK_EQ_U64(aead_digest_pick_impl(AEAD_DIGEST_SHA512),
                          AEAD_DIGEST_IMPL_AVX2);
        /* The measured exclusion, asserted from the auto side: BLAKE2's AVX2
         * tier is slower than the portable kernel, so auto must not pick it
         * even where the ISA exists. */
        AEAD_CHECK_EQ_U64(aead_digest_pick_impl(AEAD_DIGEST_BLAKE2B),
                          AEAD_DIGEST_IMPL_SOFT);
        AEAD_CHECK_EQ_U64(aead_digest_pick_impl(AEAD_DIGEST_MD5),
                          AEAD_DIGEST_IMPL_MD5_AVX2);
    }
    if (aead_cpu_has(AEAD_CPU_BMI) != 0) {
        AEAD_CHECK_EQ_U64(aead_digest_pick_impl(AEAD_DIGEST_SHA3_256),
                          AEAD_DIGEST_IMPL_BMI);
    }
    if (aead_cpu_has(AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL
                     | AEAD_CPU_AVX512BW) != 0) {
        /* AVX-512 is present but deliberately not auto-selected for SHA-3. */
        AEAD_CHECK(aead_digest_pick_impl(AEAD_DIGEST_SHA3_256)
                   != AEAD_DIGEST_IMPL_AVX512);
    }
}
#endif

/*
 * Kernel-execution liveness for the ARMCE digest tiers.
 *
 * The dispatch log above proves a tier was SELECTED.  It cannot prove the tier
 * was EXECUTED: a dispatcher that picks ARMCE and then falls through to the
 * portable kernel reports the same tier and produces the same bytes, so both
 * the log and every KAT stay green.  That is exactly the shape of the wiring
 * bug this test was added for (discover D-283): the SHA-3 and SM3 kernels were
 * compiled with the right ISA flags from the day they were written, but no
 * dispatcher branch named them, so AArch64 ran the portable kernels while
 * claiming nothing.
 *
 * aead_arm_ce_digest_calls is incremented inside the kernel bodies
 * (src/arm/sha3_sm3_ce.c), so it can only move if the kernel really ran.
 * Skipped -- not failed -- when the CPU or the pin makes auto selection
 * unobservable, for the same reason digest_auto_selection_liveness skips.
 */
#if defined(AEAD_ARCH_ARM64)
extern unsigned long aead_arm_ce_digest_calls;

AEAD_TEST(digest_armce_kernel_execution)
{
    static const uint8_t msg[64] = { 0x61, 0x62, 0x63 };
    aead_digest_ctx ctx;





































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































    /* Degenerate input must not crash or invent bits. */
    AEAD_CHECK(aead_riscv_zkn_parse_isa("") == 0u);
    AEAD_CHECK(aead_riscv_zkn_parse_isa("isa") == 0u);
    AEAD_CHECK(aead_riscv_zkn_parse_isa(NULL) == 0u);
#else
    printf("riscv_zkn_isa_mapping: skipped (not a RISC-V build)\n");
#endif
}

AEAD_TEST(digest_gate_matches_cpu)
{
    const char *want = getenv("AEAD_GATE_TIER");
    unsigned expect_impl;
    aead_digest_alg alg;
    unsigned got;
    int isa_present;
    int auto_by_contract;

    if (want == NULL || want[0] == '\0') {
        printf("gate: no AEAD_GATE_TIER set, nothing to check\n");
        return;
    }

    /*
     * Each tier serves a specific algorithm family; asking the wrong one makes
     * pick_impl() fall through to auto and the test would measure nothing.
     * `auto_by_contract` records whether the tier is supposed to win
     * auto-selection when its ISA is present.  Three tiers are deliberately
     * excluded from auto even on capable hardware:
     *   avx512      -- measured slower than BMI for SHA-3 (see digest_api.c)
     *   ppc-sha     -- its single-stream entry does 4x redundant work
     *   blake2-avx2 -- measured 11.3-18.0% slower than portable for BLAKE2b
     *                  and it turns perf-floor-gate.sh from PASS into FAIL
     * For those the only assertion is the safety one: never active without the
     * ISA.  The tiers are still listed here so that a request for one is
     * validated rather than rejected as an unknown name -- that rejection was
     * audit finding R-2/R-3.
     */
    if (strcmp(want, "shani") == 0) {
        expect_impl = AEAD_DIGEST_IMPL_SHANI;
        alg = AEAD_DIGEST_SHA256;
        auto_by_contract = 1;
    } else if (strcmp(want, "avx2") == 0) {
        expect_impl = AEAD_DIGEST_IMPL_AVX2;
        alg = AEAD_DIGEST_SHA512;
        auto_by_contract = 1;
    } else if (strcmp(want, "blake2-avx2") == 0) {
        expect_impl = AEAD_DIGEST_IMPL_BLAKE2_AVX2;
        alg = AEAD_DIGEST_BLAKE2B;
        auto_by_contract = 0;
    } else if (strcmp(want, "avx512") == 0) {
        expect_impl = AEAD_DIGEST_IMPL_AVX512;
        alg = AEAD_DIGEST_SHA3_256;
        auto_by_contract = 0;
    } else if (strcmp(want, "bmi") == 0) {
        expect_impl = AEAD_DIGEST_IMPL_BMI;
        alg = AEAD_DIGEST_SHA3_256;
        auto_by_contract = 1;
    } else if (strcmp(want, "md5-avx2") == 0) {
        expect_impl = AEAD_DIGEST_IMPL_MD5_AVX2;
        alg = AEAD_DIGEST_MD5;
        auto_by_contract = 1;
    } else if (strcmp(want, "ppc-sha") == 0) {
        expect_impl = AEAD_DIGEST_IMPL_PPC_SHA;
        alg = AEAD_DIGEST_SHA256;
        auto_by_contract = 0;
    } else if (strcmp(want, "s390x-kimd") == 0) {
        expect_impl = AEAD_DIGEST_IMPL_S390X_KIMD;
        alg = AEAD_DIGEST_SHA256;
        auto_by_contract = 1;
    } else if (strcmp(want, "s390x-kimd-sha512") == 0) {
        /* Same tier id, different function code.  The gate for SHA-512 is a
         * separate bit, so it needs its own round trip: asserting the SHA-256
         * node says nothing about whether fc=3 was wired (discover D-287). */
        expect_impl = AEAD_DIGEST_IMPL_S390X_KIMD;
        alg = AEAD_DIGEST_SHA512;
        auto_by_contract = 1;
    } else if (strcmp(want, "riscv-zkn") == 0) {
        expect_impl = AEAD_DIGEST_IMPL_RISCV_ZKN;
        alg = AEAD_DIGEST_SHA256;
        auto_by_contract = 1;
    } else if (strcmp(want, "riscv-zkn-sha512") == 0) {
        /* Same tier, the other Zknh opcode group.  Separate entry for the same
         * reason as s390x-kimd-sha512: one family's gate says nothing about
         * the other's wiring. */
        expect_impl = AEAD_DIGEST_IMPL_RISCV_ZKN;
        alg = AEAD_DIGEST_SHA512;
        auto_by_contract = 1;
    } else {
        AEAD_CHECK_MSG(0, "unknown AEAD_GATE_TIER");
        return;
    }

    switch (expect_impl) {
    case AEAD_DIGEST_IMPL_SHANI:
        isa_present = aead_cpu_has(AEAD_CPU_SHA) != 0;
        break;
    case AEAD_DIGEST_IMPL_AVX2:
    case AEAD_DIGEST_IMPL_MD5_AVX2:
    case AEAD_DIGEST_IMPL_BLAKE2_AVX2:
        isa_present = aead_cpu_has(AEAD_CPU_AVX2) != 0;
        break;
    case AEAD_DIGEST_IMPL_AVX512:
        isa_present = aead_cpu_has(AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL
                                   | AEAD_CPU_AVX512BW) != 0;
        break;
    case AEAD_DIGEST_IMPL_BMI:
        isa_present = aead_cpu_has(AEAD_CPU_BMI) != 0;
        break;
    case AEAD_DIGEST_IMPL_PPC_SHA:
        isa_present = aead_cpu_has(AEAD_CPU_PPC_CRYPTO) != 0;
        break;
#if defined(AEAD_ARCH_S390X)
    case AEAD_DIGEST_IMPL_S390X_KIMD:
        /* The gate must track the function code of the algorithm under test,
         * not a single hard-coded code: asserting SHA-512's gate against the
         * SHA-256 bit would pass on a machine that advertises only one. */
        isa_present = (aead_s390x_cpacf_caps()
                       & ((alg == AEAD_DIGEST_SHA256)
                              ? AEAD_S390X_CAP_KIMD_SHA256
                              : AEAD_S390X_CAP_KIMD_SHA512)) != 0;
        break;
#endif
#if defined(AEAD_ARCH_RISCV64)
    case AEAD_DIGEST_IMPL_RISCV_ZKN:
        isa_present = ((unsigned)aead_riscv_zkn_available()
                       & AEAD_RV_ZKNH) != 0u;
        break;
#endif
    default:
        isa_present = 0;
        break;
    }

    got = aead_digest_pick_impl(alg);
    printf("gate: %s requested for %s -> %s (isa_present=%d auto=%d)\n", want,
           aead_digest_name(alg), aead_digest_impl_name(got), isa_present,
           auto_by_contract);

    /* Safety invariant, always: the tier is never active without its ISA.
     * Violating this is a SIGILL, not a wrong digest. */
    if (got == expect_impl) {
        AEAD_CHECK(isa_present);
    }

    /* Liveness invariant for tiers that are supposed to win auto: if the ISA is
     * there, the tier must actually be selected (otherwise the "hardware
     * accelerated" claim is false). */
    if (auto_by_contract != 0 && isa_present != 0) {
        AEAD_CHECK_EQ_U64(got, expect_impl);
    }

    /* And when the ISA is genuinely absent, the tier must not be active.  It is
     * NOT required to fall back to soft: another tier of the same platform may
     * legitimately win auto (requesting "ppc-sha" on x86 falls through to the
     * x86 auto answer, which is correct). */
    if (isa_present == 0) {
        AEAD_CHECK(got != expect_impl);
    }
}
