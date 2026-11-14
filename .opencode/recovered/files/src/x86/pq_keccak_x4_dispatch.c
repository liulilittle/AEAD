


















#include "aead/aead_cpu.h"

/* 0 = not resolved, 1 = AVX2, 2 = AVX-512VL */
static int x4_tier;

unsigned aead_pq_keccak_x4_backend(void)
{
    int t = __atomic_load_n(&x4_tier, __ATOMIC_RELAXED);

    if (t == 0) {
        /* AVX-512VL is only usable when the OS enabled opmask/ZMM state
         * (XCR0), which aead_cpu_has() already requires for AVX512F. */
        t = (aead_cpu_has(AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL) != 0) ? 2 : 1;
        __atomic_store_n(&x4_tier, t, __ATOMIC_RELAXED);
    }
    return (unsigned)t;
}

void aead_pq_keccakf1600_x4_dispatch(uint64_t s[4][25])
{
    if (aead_pq_keccak_x4_backend() == 2u) {
        aead_pq_keccakf1600_x4_avx512vl(s);
        return;
    }
    aead_pq_keccakf1600_x4_avx2(s);
}

void aead_test_pq_keccak_x4_reset(void)
{
    __atomic_store_n(&x4_tier, 0, __ATOMIC_RELAXED);
