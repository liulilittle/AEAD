










































































































































/* ---------------- splice / extract between SoA and the wide register ---- */

static rcv rc2b_splice(rcv128 part[RC2_GROUPS][4], unsigned w)
{
#if RC2_Z
    rcv v = _mm512_castsi128_si512(part[0][w]);
    unsigned g;

    for (g = 1u; g < RC2_GROUPS; g++) {
        v = _mm512_inserti32x4(v, part[g][w], (int)g);
    }
    return v;
#else
    return _mm256_inserti128_si256(
        _mm256_castsi128_si256(part[0][w]), part[1][w], 1);
#endif
}

static rcv128 rc2b_slice(rcv v, unsigned g)
{
#if RC2_Z
    return _mm512_extracti32x4_epi32(v, (int)g);
#else
    return _mm256_extracti128_si256(v, (int)g);
#endif
}

/*













/*
 * Eight independent lookups per half of the register.
 *
 * Kept out of line for the same reason rc2_gather16 is (discover D-279): when
 * the gathers are inlined back to back GCC re-materialises the all-ones mask
 * before each one, and QEMU's TCG mis-emulates that sequence.  The call keeps
 * the rolled form, which QEMU executes correctly.
 */
static __attribute__((noinline)) rcv rc2b_gather(rcv idx, const uint32_t *tbl)
{
#if RC2_Z
    rcv lo = _mm512_cvtepu16_epi32(_mm512_castsi512_si256(idx));
    rcv hi = _mm512_cvtepu16_epi32(_mm512_extracti64x4_epi64(idx, 1));
    rcv g0 = _mm512_i32gather_epi32(lo, (const void *)tbl, 4);
    rcv g1 = _mm512_i32gather_epi32(hi, (const void *)tbl, 4);
    __m256i a = _mm512_cvtepi32_epi16(g0);
    __m256i b = _mm512_cvtepi32_epi16(g1);

    return _mm512_inserti64x4(_mm512_castsi256_si512(a), b, 1);
#else
    rcv lo = _mm256_cvtepu16_epi32(_mm256_castsi256_si128(idx));
    rcv hi = _mm256_cvtepu16_epi32(_mm256_extracti128_si256(idx, 1));
    rcv g0 = _mm256_i32gather_epi32((const int *)(const void *)tbl, lo, 4);
    rcv g1 = _mm256_i32gather_epi32((const int *)(const void *)tbl, hi, 4);

    /* packus interleaves within each 128-bit lane; 0xD8 restores block order. */
    return _mm256_permute4x64_epi64(_mm256_packus_epi32(g0, g1), 0xD8);
