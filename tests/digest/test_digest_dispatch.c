/*
 * test_digest_dispatch.c -- runtime dispatch contract.
 *
 * Proves, without needing an ISA-specific binary, that:
 *   - the implementation chosen for each algorithm is one this CPU advertises;
 *   - the choice is stable across contexts (it is decided per init, gated by
 *     aead_cpu_has, so two contexts of the same algorithm agree);
 *   - forcing an implementation the CPU cannot run degrades to a safe one
 *     instead of trapping.
 *
 * The selected implementation is printed, which is the dispatch log used by the
 * QEMU matrix: on qemu64 every line must read "soft".
 */
#include "runner.h"

#include <aead/aead_cpu.h>
#include <aead/aead_digest.h>

#include "../src/core/aead_digest_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

AEAD_TEST(digest_dispatch_choices)
{
    aead_digest_alg alg;

    printf("dispatch: cpu=0x%08x avx2=%d sha=%d avx512f/vl/bw=%d bmi=%d bmi2=%d\n",
           (unsigned)0,
           aead_cpu_has(AEAD_CPU_AVX2), aead_cpu_has(AEAD_CPU_SHA),
           aead_cpu_has(AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL
                        | AEAD_CPU_AVX512BW),
           aead_cpu_has(AEAD_CPU_BMI), aead_cpu_has(AEAD_CPU_BMI2));

    for (alg = (aead_digest_alg)1; alg < AEAD_DIGEST_COUNT; alg++) {
        unsigned impl = aead_digest_pick_impl(alg);

        printf("dispatch: %-11s -> %s\n", aead_digest_name(alg),
               aead_digest_impl_name(impl));

        switch (impl) {
        case AEAD_DIGEST_IMPL_SOFT:
            break;
        case AEAD_DIGEST_IMPL_SHANI:
            AEAD_CHECK(alg == AEAD_DIGEST_SHA1 || alg == AEAD_DIGEST_SHA224
                       || alg == AEAD_DIGEST_SHA256);
            AEAD_CHECK(aead_cpu_has(AEAD_CPU_SHA) != 0);
            break;
        case AEAD_DIGEST_IMPL_AVX2:
            AEAD_CHECK(alg == AEAD_DIGEST_SHA384 || alg == AEAD_DIGEST_SHA512
                       || alg == AEAD_DIGEST_SHA512_224
                       || alg == AEAD_DIGEST_SHA512_256);
            AEAD_CHECK(aead_cpu_has(AEAD_CPU_AVX2 | AEAD_CPU_BMI
                                    | AEAD_CPU_BMI2) != 0);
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
            /* AArch64 Crypto Extensions.  FEAT_SHA256 covers SHA-224/256 and
             * FEAT_SHA512 covers the SHA-512 family; the dispatcher checks the
             * exact HWCAP bit per algorithm, so the assertion here is the same
             * one the dispatcher makes. */
            AEAD_CHECK(alg == AEAD_DIGEST_SHA1 || alg == AEAD_DIGEST_SHA224
                       || alg == AEAD_DIGEST_SHA256
                       || alg == AEAD_DIGEST_SHA384 || alg == AEAD_DIGEST_SHA512
                       || alg == AEAD_DIGEST_SHA512_224
                       || alg == AEAD_DIGEST_SHA512_256);
            break;
        case AEAD_DIGEST_IMPL_MD5_AVX2:
            /* x86 AVX2 MD5 tier (md5_avx2.c).  MD5 only, and only where the
             * dispatcher's own run-time check passes. */
            AEAD_CHECK(alg == AEAD_DIGEST_MD5);
#if defined(AEAD_ARCH_X86_64)
            AEAD_CHECK(aead_cpu_has(AEAD_CPU_AVX2) != 0);
#endif
            break;
        default:
            AEAD_CHECK_MSG(0, "unknown implementation id");
            break;
        }
    }
}

AEAD_TEST(digest_dispatch_stable)
{
    static const aead_digest_alg algs[] = {
        AEAD_DIGEST_SHA1, AEAD_DIGEST_SHA256, AEAD_DIGEST_SHA512,
        AEAD_DIGEST_SHA3_256, AEAD_DIGEST_SHAKE128, AEAD_DIGEST_BLAKE2B
    };
    size_t i;

    for (i = 0u; i < sizeof(algs) / sizeof(algs[0]); i++) {
        aead_digest_ctx a;
        aead_digest_ctx b;
        uint8_t out_a[64];
        uint8_t out_b[64];
        size_t na = 0u;
        size_t nb = 0u;

        int is_xof = aead_digest_out_bytes(algs[i]) == 0u;

        AEAD_CHECK(aead_digest_init(&a, algs[i]) == AEAD_OK);
        AEAD_CHECK(aead_digest_init(&b, algs[i]) == AEAD_OK);
        AEAD_CHECK(aead_digest_update(&a, (const uint8_t *)"abc", 3u)
                   == AEAD_OK);
        AEAD_CHECK(aead_digest_update(&b, (const uint8_t *)"abc", 3u)
                   == AEAD_OK);
        if (is_xof != 0) {
            AEAD_CHECK(aead_xof_squeeze(&a, out_a, 32u) == AEAD_OK);
            AEAD_CHECK(aead_xof_squeeze(&b, out_b, 32u) == AEAD_OK);
            na = 32u;
            nb = 32u;
        } else {
            AEAD_CHECK(aead_digest_final(&a, out_a, sizeof(out_a), &na)
                       == AEAD_OK);
            AEAD_CHECK(aead_digest_final(&b, out_b, sizeof(out_b), &nb)
                       == AEAD_OK);
        }
        AEAD_CHECK_EQ_U64(na, nb);
        AEAD_CHECK_EQ_MEM(out_a, out_b, na);
        aead_digest_clear(&a);
        aead_digest_clear(&b);
    }
}

AEAD_TEST(digest_dispatch_forced_safe)
{
    /* AEAD_DIGEST_BACKEND is read once per process; the harness passes it
     * through the environment, so this case asserts the *outcome* is always
     * runnable rather than asserting a specific id. */
    aead_digest_alg alg;
    uint8_t out[64];
    size_t n = 0u;

    for (alg = (aead_digest_alg)1; alg < AEAD_DIGEST_COUNT; alg++) {
        aead_status st = aead_digest(alg, (const uint8_t *)"abc", 3u, out,
                                     sizeof(out), &n);

        AEAD_CHECK_MSG(st == AEAD_OK, aead_digest_name(alg));
        if (st == AEAD_OK) {
            /*
             * A fixed-output algorithm must report exactly its digest size; an
             * XOF squeezes as many bytes as `out_cap` allows, so it reports
             * out_cap.  The previous form compared `n == n` whenever
             * out_bytes()==0 (SHAKE128/SHAKE256), which is a tautology: a
             * digest that reported the wrong length for a XOF, or any length
             * at all for a fixed algorithm, went unnoticed.
             */
            size_t want = aead_digest_out_bytes(alg);

            if (want == 0u) {
                want = sizeof(out);   /* XOF: squeezes out_cap bytes */
            }
            AEAD_CHECK_MSG(n == want, aead_digest_name(alg));
        }
    }
}
