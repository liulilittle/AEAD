



































































































































































        }
        /* "soft" and every unknown name keep the portable permutation. */
    }
    g_keccak_backend = tier;
    aead_atomic_store_u32(&g_keccak_state, PQ_READY);
}

unsigned aead_pq_keccak_backend(void)
{
    keccak_resolve();
    return aead_atomic_load_u32(&g_keccak_state) == PQ_READY
               ? g_keccak_backend : AEAD_PQ_BACKEND_SOFT;
}

/*
 * BMI1 tier for the single-stream permutation.
 *
 * Separate from both tiers above because it is a SCALAR kernel: it has the
 * same round structure as the portable permutation and only replaces chi's
 * `(~b[x+1]) & b[x+2]` with BMI1's ANDN.  It therefore wins where the vector
 * kernels lose (measured 577 vs 674 cycles, 1.17x, see aead_pq_internal.h).
 *
 * Honouring the environment here matters: AEAD_PQ_BACKEND=soft must reach the
 * portable permutation for the differential test, and an avx2/neon pin must
 * keep the vector kernel.  Only "auto" (or an explicit "bmi") takes this tier.
 */
#define KECCAK_BMI_UNRESOLVED 0u
#define KECCAK_BMI_READY      1u

static uint32_t g_keccak_bmi_state = KECCAK_BMI_UNRESOLVED;
static int g_keccak_bmi_ok = 0;

int aead_pq_keccak_bmi(void)
{
    if (aead_atomic_load_u32(&g_keccak_bmi_state) != KECCAK_BMI_READY) {
        if (aead_atomic_cas_u32(&g_keccak_bmi_state, KECCAK_BMI_UNRESOLVED,
                                PQ_BUSY)) {
            int ok = 0;

#if defined(AEAD_ARCH_X86_64)
            {
                const char *env = getenv("AEAD_PQ_BACKEND");

                if (env == NULL) {
                    env = getenv("AEAD_FORCE_BACKEND");
                }
                if (env != NULL) {
                    /* soft and the vector pins both keep this tier out. */
                    ok = (strcmp(env, "soft") != 0
                          && strcmp(env, "avx2") != 0
                          && strcmp(env, "neon") != 0)
                             ? (aead_cpu_has(AEAD_CPU_BMI) != 0) : 0;
                } else {
                    ok = aead_cpu_has(AEAD_CPU_BMI) != 0;
                }
            }
#endif
            g_keccak_bmi_ok = ok;
            aead_atomic_store_u32(&g_keccak_bmi_state, KECCAK_BMI_READY);
        } else {
            while (aead_atomic_load_u32(&g_keccak_bmi_state)
                   != KECCAK_BMI_READY) {
                /* Bounded spin, same reasoning as keccak_resolve(). */
            }
        }
    }
    return g_keccak_bmi_ok;
}

void aead_pq_note_simd_call(void)
{
#if defined(AEAD_ENABLE_TEST_HOOKS)
#  if defined(AEAD_SINGLE_THREADED) || defined(AEAD_SINGLE_THREADED_INIT)
    g_pq_simd_calls++;
#  elif defined(__GNUC__) || defined(__clang__)
    (void)__atomic_add_fetch(&g_pq_simd_calls, 1u, __ATOMIC_RELAXED);
#  elif defined(_MSC_VER)
    (void)_InterlockedIncrement64((volatile __int64 *)&g_pq_simd_calls);
#  else
    g_pq_simd_calls++;
#  endif
#endif
}

