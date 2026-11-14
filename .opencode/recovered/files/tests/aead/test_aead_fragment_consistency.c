









































#define FRAG_MAX 1024
#define FRAG_AAD 20

static uint8_t g_key[32];
static uint8_t g_nonce[12];
static uint8_t g_nonce7[7];
static uint8_t g_nonce24[24];
static uint8_t g_pt[FRAG_MAX];
static uint8_t g_aad[FRAG_AAD];
static uint8_t g_ct_ref[FRAG_MAX];
static uint8_t g_ct_got[FRAG_MAX];
static uint8_t g_tag_ref[16];
static uint8_t g_tag_got[16];


static const size_t g_lens[] = {
    1u, 16u, 17u, 32u, 63u, 64u, 65u, 160u, 256u, 511u, 512u, 1024u
};

/* Fragment sizes to try.  These cross the 16-byte block, the 32-byte CTS hold
 * and the 64-byte vector width, so a bypass that only handles aligned input is
 * exercised on both sides of its precondition. */
static const size_t g_splits[] = { 1u, 5u, 16u, 17u, 33u, 64u, 100u };






















                       const size_t *frags, size_t nf, int *ok)
{
    aead_key k;
    aead_any_stream st;
    size_t pos = 0u;
    size_t n = 0u;
    size_t f;
    size_t got;

    *ok = 0;
    AEAD_CHECK(aead_key_init(&k, cipher, g_key, 16u) == AEAD_OK);
    if (aead_any_stream_init(&st, mode, &k, g_nonce, sizeof(g_nonce),
                             FRAG_AAD, 1, len, 1, 16u) != AEAD_OK) {
        aead_key_clear(&k);
        return 0u;
    }
    if (aead_any_stream_aad(&st, g_aad, FRAG_AAD) != AEAD_OK) {
        aead_any_stream_clear(&st);
        aead_key_clear(&k);
        return 0u;
    }
    for (f = 0u; f < nf; f++) {
        if (aead_any_stream_update(&st, g_pt + pos, frags[f], g_ct_got + n,
                                   sizeof(g_ct_got) - n, &got) != AEAD_OK) {
            aead_any_stream_clear(&st);
            aead_key_clear(&k);
            return 0u;
        }
        pos += frags[f];
        n += got;
    }
    if (aead_any_stream_final_encrypt(&st, g_ct_got + n,
                                      sizeof(g_ct_got) - n, &got,
                                      g_tag_got, 16u) != AEAD_OK) {
        aead_any_stream_clear(&st);
        aead_key_clear(&k);
        return 0u;
    }
    n += got;
    aead_any_stream_clear(&st);
    aead_key_clear(&k);
    *ok = 1;
    return n;
}

static size_t any_open(aead_mode mode, aead_cipher cipher, size_t ct_len,
                       const size_t *frags, size_t nf, int *ok)
{
    aead_key k;
    aead_any_stream st;
    size_t pos = 0u;
    size_t n = 0u;
    size_t f;
    size_t got;

    *ok = 0;
    AEAD_CHECK(aead_key_init(&k, cipher, g_key, 16u) == AEAD_OK);
    memset(g_pt_back, 0xEE, sizeof(g_pt_back));
    if (aead_any_stream_init_decrypt(&st, mode, &k, g_nonce, sizeof(g_nonce),
                                     FRAG_AAD, 1, ct_len, 1, 16u) != AEAD_OK) {
        aead_key_clear(&k);
        return 0u;
    }
    if (aead_any_stream_aad(&st, g_aad, FRAG_AAD) != AEAD_OK) {
        aead_any_stream_clear(&st);
        aead_key_clear(&k);
        return 0u;
    }
    for (f = 0u; f < nf; f++) {
        if (aead_any_stream_update(&st, g_ct_ref + pos, frags[f],
                                   g_pt_back + n, sizeof(g_pt_back) - n,
                                   &got) != AEAD_OK) {
            aead_any_stream_clear(&st);
            aead_key_clear(&k);
            return 0u;
        }
        pos += frags[f];
        n += got;
    }
    if (aead_any_stream_final_decrypt(&st, g_pt_back + n,
                                      sizeof(g_pt_back) - n, &got,
                                      g_tag_ref, 16u) != AEAD_OK) {
        aead_any_stream_clear(&st);
        aead_key_clear(&k);
        return 0u;
    }
    n += got;
    aead_any_stream_clear(&st);
    aead_key_clear(&k);
    *ok = 1;
    return n;
}

/* ---- ChaCha20-Poly1305 has its own context and takes the raw key ---- */

static size_t ccp_seal(const uint8_t *nonce, size_t nonce_len, size_t len,
                       const size_t *frags, size_t nf, int *ok)
{
    aead_ccp_stream st;
    size_t pos = 0u;
    size_t n = 0u;
    size_t f;
    size_t got;

    *ok = 0;








































































































/* Drive one (spec, backend, length) triple through every fragmentation. */
static int run_one(const frag_spec *sp, size_t len)
{
    const char *name = sp->name;
    size_t one[1];
    size_t fr[8];
    size_t ct_len;
    size_t got;
    size_t si;
    size_t nf;
    int ok;
    int bad = 0;

    /* Reference: one shot. */
    one[0] = len;
    ct_len = seal_with(sp, len, one, 1u, &ok);
    if (!ok || ct_len != len) {
        printf("    %s: one-shot seal failed at n=%u\n", name, (unsigned)len);
        return 1;
    }
    memcpy(g_ct_ref, g_ct_got, ct_len);
    memcpy(g_tag_ref, g_tag_got, 16u);

    got = open_with(sp, ct_len, one, 1u, &ok);
    if (!ok || got != len || memcmp(g_pt_back, g_pt, len) != 0) {
        printf("    %s: one-shot open failed at n=%u (got=%u)\n", name,
               (unsigned)len, (unsigned)got);
        return 1;
    }

    for (si = 0u; si < sizeof(g_splits) / sizeof(g_splits[0]); si++) {
        for (nf = 2u; nf <= 3u; nf++) {
            if (!split_frags(len, g_splits[si], fr, nf)) {
                continue;
            }
            got = seal_with(sp, len, fr, nf, &ok);
            if (!ok || got != ct_len
                || memcmp(g_ct_got, g_ct_ref, ct_len) != 0
                || memcmp(g_tag_got, g_tag_ref, 16u) != 0) {
                printf("    %s: seal %u-frag(%u) mismatch at n=%u\n", name,
                       (unsigned)nf, (unsigned)g_splits[si], (unsigned)len);
                return 1;
            }
            got = open_with(sp, ct_len, fr, nf, &ok);
            if (!ok || got != len || memcmp(g_pt_back, g_pt, len) != 0) {
                printf("    %s: open %u-frag(%u) failed at n=%u (got=%u)\n",
                       name, (unsigned)nf, (unsigned)g_splits[si],
                       (unsigned)len, (unsigned)got);
                return 1;






























AEAD_TEST(aead_fragment_consistency)
{
    size_t i;
    int bad = 0;

    for (i = 0u; i < sizeof(g_key); i++) {
        g_key[i] = (uint8_t)(0x21u + i);
    }
    for (i = 0u; i < sizeof(g_nonce); i++) {
        g_nonce[i] = (uint8_t)(0x11u + i);
    }
    for (i = 0u; i < sizeof(g_nonce7); i++) {
        g_nonce7[i] = (uint8_t)(0x01u + i);
    }
    for (i = 0u; i < sizeof(g_nonce24); i++) {
        g_nonce24[i] = (uint8_t)(0x40u + i);
    }
    for (i = 0u; i < sizeof(g_pt); i++) {
        g_pt[i] = (uint8_t)(i * 37u + 9u);
    }
    for (i = 0u; i < FRAG_AAD; i++) {
        g_aad[i] = (uint8_t)(0xA0u + i);
    }

    bad += run_mode(&(frag_spec){ "AES-GCM", AEAD_MODE_GCM,
                                   AEAD_CIPHER_AES_128, g_nonce, 12u });
    bad += run_mode(&(frag_spec){ "SM4-GCM", AEAD_MODE_GCM,
                                   AEAD_CIPHER_SM4, g_nonce, 12u });
    bad += run_mode(&(frag_spec){ "AES-CCM", AEAD_MODE_CCM,
                                   AEAD_CIPHER_AES_128, g_nonce7, 7u });
    bad += run_mode(&(frag_spec){ "SM4-CCM", AEAD_MODE_CCM,
                                   AEAD_CIPHER_SM4, g_nonce7, 7u });
    bad += run_mode(&(frag_spec){ "AES-EAX", AEAD_MODE_EAX,
                                   AEAD_CIPHER_AES_128, g_nonce, 12u });
    bad += run_mode(&(frag_spec){ "AES-OCB", AEAD_MODE_OCB,
                                   AEAD_CIPHER_AES_128, g_nonce, 12u });
    bad += run_mode(&(frag_spec){ "ChaCha20-Poly1305", AEAD_MODE_NONE,
                                   AEAD_CIPHER_AES_128, g_nonce, 12u });
    bad += run_mode(&(frag_spec){ "XChaCha20-Poly1305", AEAD_MODE_NONE,
                                   AEAD_CIPHER_AES_128, g_nonce24, 24u });

    AEAD_CHECK(aead_backend_force(AEAD_BACKEND_AUTO) == AEAD_OK);
    AEAD_CHECK_EQ_U64((uint64_t)bad, 0u);
}
