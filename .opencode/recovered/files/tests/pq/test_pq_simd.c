






















































































































































































































AEAD_TEST(pq_simd_mldsa_ntt_matches_soft)
{
#if defined(AEAD_ARCH_X86_64)
    unsigned accel = AEAD_PQ_BACKEND_AVX2;

    if (aead_cpu_has(AEAD_CPU_AVX2) == 0) {
        (void)printf("  skip: no ML-DSA SIMD tier on this CPU/build\n");
        return;
    }
    AEAD_CHECK_EQ_U64((unsigned)mldsa_kernel(0, accel), 0u);
    AEAD_CHECK_EQ_U64((unsigned)mldsa_kernel(1, accel), 0u);
#else
    (void)printf("  skip: ML-DSA SIMD is x86-only\n");
#endif

































































































































































































































































































































































































































































































































































































AEAD_TEST(pq_simd_keccak_x4_tiers)
{
    uint64_t src[4][25];
    uint64_t ref[4][25];
    uint64_t got[4][25];
    unsigned t;
    unsigned l;
    unsigned i;
    unsigned bad = 0u;
    unsigned tier;
    uint64_t before;

    tier = aead_pq_keccak_x4_backend();
    AEAD_CHECK(tier == 1u || tier == 2u);
    /* The tier must follow the CPU, not a constant: pinning it to AVX2 on a
     * machine that has AVX-512VL would leave the faster TU unreachable. */
    {
        int want = aead_cpu_has(AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL);
        AEAD_CHECK_EQ_U64(tier, (want != 0) ? 2u : 1u);
    if (aead_cpu_has(AEAD_CPU_AVX2) == 0) {
        (void)printf("  skip: no AVX2 x4 keccak tier on this CPU/build\n");
    for (t = 0u; t < 40u; t++) {
        for (l = 0u; l < 4u; l++) {
            for (i = 0u; i < 25u; i++) {
                src[l][i] = (uint64_t)(t * 97u + l * 25u + i) *
                            UINT64_C(0x9e3779b97f4a7c15) + (uint64_t)(t + i);
    /* The tier must follow the CPU, not a constant: pinning it to AVX2 on a
     * machine that has AVX-512VL would leave the faster TU unreachable. */
            aead_pq_keccakf1600(ref[l]);
        int want = aead_cpu_has(AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL);
        AEAD_CHECK_EQ_U64(tier, (want != 0) ? 2u : 1u);
        memcpy(got, src, sizeof(got));
        aead_pq_keccakf1600_x4_avx2(got);
        if (memcmp(got, ref, sizeof(ref)) != 0) {
        for (l = 0u; l < 4u; l++) {
            for (i = 0u; i < 25u; i++) {
                src[l][i] = (uint64_t)(t * 97u + l * 25u + i) *
                            UINT64_C(0x9e3779b97f4a7c15) + (uint64_t)(t + i);
        if (memcmp(got, ref, sizeof(ref)) != 0) {
            memcpy(ref[l], src[l], sizeof(ref[l]));
            aead_pq_keccakf1600(ref[l]);
        memcpy(got, src, sizeof(got));
        aead_pq_keccakf1600_x4_dispatch(got);
        if (memcmp(got, ref, sizeof(ref)) != 0) {
        aead_pq_keccakf1600_x4_avx2(got);
        if (memcmp(got, ref, sizeof(ref)) != 0) {
            bad++;
    AEAD_CHECK_EQ_U64(bad, 0u);
        memcpy(got, src, sizeof(got));
    /* The dispatcher must enter an ISA kernel, not the scalar path. */
        if (memcmp(got, ref, sizeof(ref)) != 0) {
    AEAD_CHECK((aead_pq_keccak_x4_backend() == 1u) ||
               (aead_pq_keccak_x4_backend() == 2u));
        memcpy(got, src, sizeof(got));
        aead_pq_keccakf1600_x4_dispatch(got);
    AEAD_CHECK_EQ_U64(aead_pq_simd_calls() - before, 1u);
            bad++;
        }
    }
AEAD_TEST(pq_simd_keccak_auto_not_wired)
{
    /* The dispatcher must enter an ISA kernel, not the scalar path. */
    aead_test_pq_keccak_x4_reset();
    AEAD_CHECK((aead_pq_keccak_x4_backend() == 1u) ||
               (aead_pq_keccak_x4_backend() == 2u));
    before = aead_pq_simd_calls();
    aead_pq_keccakf1600_x4_dispatch(got);
    AEAD_CHECK_EQ_U64(aead_pq_simd_calls() - before, 1u);
    set_backend("auto");
    if (aead_pq_backend() == AEAD_PQ_BACKEND_SOFT) {
        (void)printf("  skip: no PQ SIMD tier on this CPU/build\n");
        return;
    uint64_t st[25];
    AEAD_CHECK_EQ_U64(aead_pq_keccak_backend(), AEAD_PQ_BACKEND_SOFT);
    before = aead_pq_simd_calls();
    aead_pq_keccakf1600(st);
    AEAD_CHECK_EQ_U64(aead_pq_simd_calls(), before);
    (void)printf("  auto: pq tier=%s, keccak tier=soft (vector kernel is"
                 " opt-in)\n", aead_pq_backend_name());
    set_backend("soft");
}
