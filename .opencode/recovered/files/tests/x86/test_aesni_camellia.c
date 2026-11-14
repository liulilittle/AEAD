















































































































































































































































































































































































/* ------------------------------------------------------------------ */
/* GFNI kernel (camellia_gfni.c)                                       */
/* ------------------------------------------------------------------ */

AEAD_TEST(camellia_gfni_capability_matches_the_feature_bits)
{
    /* The kernel is compiled with -mgfni -mavx2, so it may run only when both
     * bits are present.  This also pins the flag rule so a future build change
     * that adds a wider form must revisit the predicate. */
    AEAD_CHECK(aead_camellia_gfni_ok() ==
               (aead_cpu_has(AEAD_CPU_GFNI | AEAD_CPU_AVX2) != 0));
}

AEAD_TEST(camellia_gfni_rfc3713_kat)
{
    /* CANNOT RUN: drives the -mgfni kernel directly, so on a CPU without
     * GFNI+AVX2 it traps instead of reporting. */
    if (!aead_camellia_gfni_ok()) {
        return;
    }

    unsigned v;

    for (v = 0u; v < 3u; v++) {
        uint8_t key[32];
        uint8_t pt[16];
        uint8_t want[16];
        uint8_t in[32u * 16u];
        uint8_t out[32u * 16u];
        size_t klen;
        unsigned i;
        aead_camellia_key k;

        klen = decode(g_keys[v], key, sizeof(key));
        AEAD_CHECK(klen != (size_t)-1);
        AEAD_CHECK(decode(g_pt, pt, sizeof(pt)) == 16u);
        AEAD_CHECK(decode(g_ct[v], want, sizeof(want)) == 16u);

        /* Force the GFNI slot so the bulk call cannot silently fall through to
         * a different accelerated kernel on a machine that has several. */
        if (aead_backend_force(AEAD_BACKEND_GFNI) != AEAD_OK) { return; }
        AEAD_CHECK(aead_camellia_init(&k, key, klen) == AEAD_OK);

        for (i = 0u; i < 32u; i++) {
            memcpy(in + 16u * i, pt, 16u);
        }
        AEAD_CHECK(aead_camellia_encrypt_blocks(&k, in, out, 32u) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(out, want, 16u);
        AEAD_CHECK_EQ_MEM(out + 16u, want, 16u);








































































































































































































}

AEAD_TEST(camellia_gfni512_rejects_invalid_arguments)
{
    if (!aead_camellia_gfni512_ok()) {
        return;
    }

    uint8_t rk[512];
    uint8_t in[2048];
    uint8_t out[2048];
    aead_prng prng;

    aead_prng_seed(&prng, 0x5120C003u);
    aead_prng_bytes(&prng, rk, sizeof(rk));
    aead_prng_bytes(&prng, in, sizeof(in));
    memset(out, 0, sizeof(out));

    AEAD_CHECK_EQ_U64(aead_camellia_gfni512_blocks(out, in, 64u, rk, 0u), 0u);
    AEAD_CHECK_EQ_U64(aead_camellia_gfni512_blocks(out, in, 64u, rk, 17u), 0u);
    AEAD_CHECK_EQ_U64(aead_camellia_gfni512_blocks(NULL, in, 64u, rk, 18u), 0u);
    AEAD_CHECK_EQ_U64(aead_camellia_gfni512_blocks(out, NULL, 64u, rk, 18u), 0u);
    AEAD_CHECK_EQ_U64(aead_camellia_gfni512_blocks(out, in, 64u, NULL, 18u), 0u);

    /* Below one group it must consume nothing. */
    AEAD_CHECK_EQ_U64(aead_camellia_gfni512_blocks(out, in, 63u, rk, 18u), 0u);
    AEAD_CHECK_EQ_U64(aead_camellia_gfni512_blocks(out, in, 64u, rk, 18u), 64u);
    AEAD_CHECK_EQ_U64(aead_camellia_gfni512_blocks(out, in, 96u, rk, 24u), 64u);
    AEAD_CHECK_EQ_U64(aead_camellia_gfni512_blocks(out, in, 128u, rk, 18u), 128u);
}

/*
 * The width ladder must actually be walked.  A 64-block call has to reach the
 * zmm kernel; a 96-block call has to reach it once and the ymm kernel once.
 * Without this, a shim that silently dropped the widest level would still be
 * byte-correct and every other test would stay green.
 */
AEAD_TEST(camellia_gfni512_ladder_is_walked)
{
#if defined(AEAD_ENABLE_TEST_HOOKS)
    if (!aead_camellia_gfni512_ok()) {
        return;
    }

    uint8_t key[32];
    uint8_t in[256u * 16u];
    uint8_t out[256u * 16u];
    aead_camellia_key k;
    aead_prng prng;

    aead_prng_seed(&prng, 0x51204ADDu);
    aead_prng_bytes(&prng, key, sizeof(key));
    aead_prng_bytes(&prng, in, sizeof(in));

    if (aead_backend_force(AEAD_BACKEND_GFNI) != AEAD_OK) {
        return;
    }
    AEAD_CHECK(aead_camellia_init(&k, key, sizeof(key)) == AEAD_OK);

    aead_test_camellia_gfni512_reset();
    AEAD_CHECK(aead_camellia_encrypt_blocks(&k, in, out, 64u) == AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_test_camellia_gfni512_groups(), 1u);

    /* 63 pads to one 64-block zmm group: measured 0.37x of the old
     * "32 + 16 + pad16" chain (sp147_ab.c). */
    aead_test_camellia_gfni512_reset();
    AEAD_CHECK(aead_camellia_encrypt_blocks(&k, in, out, 63u) == AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_test_camellia_gfni512_groups(), 1u);

    aead_test_camellia_gfni512_reset();
    AEAD_CHECK(aead_camellia_encrypt_blocks(&k, in, out, 128u) == AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_test_camellia_gfni512_groups(), 2u);

    /* 96 = 64 + 32: the widest level once, then the ymm level. */
    aead_test_camellia_gfni512_reset();
    AEAD_CHECK(aead_camellia_encrypt_blocks(&k, in, out, 96u) == AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_test_camellia_gfni512_groups(), 1u);

    AEAD_CHECK(aead_backend_force(AEAD_BACKEND_AUTO) == AEAD_OK);
    aead_camellia_clear(&k);
#endif
}

/*
 * Short messages: 1..15 blocks are padded up to one 16-block group so the
 * cipher does not fall through to the portable loop (discover D-354).
 */

AEAD_TEST(camellia_gfni_pad_covers_short_messages)
{
