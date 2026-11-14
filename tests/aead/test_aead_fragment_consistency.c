/*
 * test_aead_fragment_consistency.c -- a streaming AEAD must produce identical
 * bytes no matter how the caller chops the input.
 *
 * Why this file exists: a padded CBC/ECB decrypt that withholds one plaintext
 * block for padding verification emitted its blocks in the wrong ORDER on every
 * update() after the first, because the bulk-kernel bypass checked the residual
 * input but not the withheld block (discover D-2026-10-22-101).  A single-call
 * test cannot see that class of defect: on the first call the withheld state is
 * empty.  The mode-layer guard for that defect lives in test_modes.c; this file
 * applies the same reasoning to the AEAD layer, which has its own withholding
 * behaviour (OCB emits up to 15 fewer bytes than it consumes, and every AEAD
 * holds the tag back until final()).
 *
 * Coverage: GCM, CCM, EAX, OCB (through the runtime-dispatched stream API;
 * AES-128 and, for GCM/CCM, SM4) and ChaCha20-Poly1305 / XChaCha20-Poly1305
 * (which have their own context and take the raw key; the nonce length picks
 * the variant), x every usable backend x 12 message lengths crossing the block
 * and bulk boundaries x 7 fragment sizes each tried as 2 and 3 fragments.
 *
 * Two properties are asserted per (mode, backend, length, fragmentation):
 *   1. fragmented seal == one-shot seal, byte for byte, INCLUDING the tag;
 *   2. fragmented open returns the original plaintext.
 * Both are needed: a seal that is self-consistent but differs from the one-shot
 * result is still wrong, and a seal/open pair that agree with each other while
 * both being wrong would be caught by the mode's own KAT, not here.
 *
 * SIV and GCM-SIV are absent deliberately: neither has a streaming API (SIV
 * needs the whole message before it can derive the synthetic IV, and GCM-SIV
 * needs the full plaintext to compute its tag), so "fragmentation" does not
 * exist for them at this layer.
 */
#include "hexio.h"
#include "runner.h"

#include <aead/aead.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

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
static uint8_t g_pt_back[FRAG_MAX];

static const size_t g_lens[] = {
    1u, 16u, 17u, 32u, 63u, 64u, 65u, 160u, 256u, 511u, 512u, 1024u
};

/* Fragment sizes to try.  These cross the 16-byte block, the 32-byte CTS hold
 * and the 64-byte vector width, so a bypass that only handles aligned input is
 * exercised on both sides of its precondition. */
static const size_t g_splits[] = { 1u, 5u, 16u, 17u, 33u, 64u, 100u };

/* Split `total` into `n` pieces of `a` bytes, the last taking the remainder.
 * Returns 0 when that is impossible (too few bytes for n-1 full pieces). */
static int split_frags(size_t total, size_t a, size_t *out, size_t n)
{
    size_t i;
    size_t used = 0u;

    if (a == 0u || n == 0u || (n - 1u) * a >= total) {
        return 0;
    }
    for (i = 0u; i + 1u < n; i++) {
        out[i] = a;
        used += a;
    }
    out[n - 1u] = total - used;
    return out[n - 1u] != 0u;
}

/* ---- GCM/CCM/EAX/OCB through the runtime-dispatched stream API ---- */

static size_t any_seal(aead_mode mode, aead_cipher cipher, size_t len,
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
    if (aead_chacha20_poly1305_stream_init(&st, g_key, nonce, nonce_len,
                                           FRAG_AAD, 1, len, 1) != AEAD_OK) {
        return 0u;
    }
    if (aead_chacha20_poly1305_stream_aad(&st, g_aad, FRAG_AAD) != AEAD_OK) {
        aead_chacha20_poly1305_stream_clear(&st);
        return 0u;
    }
    for (f = 0u; f < nf; f++) {
        if (aead_chacha20_poly1305_stream_update(&st, g_pt + pos, frags[f],
                                                 g_ct_got + n,
                                                 sizeof(g_ct_got) - n,
                                                 &got) != AEAD_OK) {
            aead_chacha20_poly1305_stream_clear(&st);
            return 0u;
        }
        pos += frags[f];
        n += got;
    }
    if (aead_chacha20_poly1305_stream_final_encrypt(&st, g_ct_got + n,
                                                    sizeof(g_ct_got) - n,
                                                    &got, g_tag_got,
                                                    16u) != AEAD_OK) {
        aead_chacha20_poly1305_stream_clear(&st);
        return 0u;
    }
    n += got;
    aead_chacha20_poly1305_stream_clear(&st);
    *ok = 1;
    return n;
}

static size_t ccp_open(const uint8_t *nonce, size_t nonce_len, size_t ct_len,
                       const size_t *frags, size_t nf, int *ok)
{
    aead_ccp_stream st;
    size_t pos = 0u;
    size_t n = 0u;
    size_t f;
    size_t got;

    *ok = 0;
    memset(g_pt_back, 0xEE, sizeof(g_pt_back));
    if (aead_chacha20_poly1305_stream_init_decrypt(&st, g_key, nonce, nonce_len,
                                                   FRAG_AAD, 1, ct_len,
                                                   1) != AEAD_OK) {
        return 0u;
    }
    if (aead_chacha20_poly1305_stream_aad(&st, g_aad, FRAG_AAD) != AEAD_OK) {
        aead_chacha20_poly1305_stream_clear(&st);
        return 0u;
    }
    for (f = 0u; f < nf; f++) {
        if (aead_chacha20_poly1305_stream_update(&st, g_ct_ref + pos, frags[f],
                                                 g_pt_back + n,
                                                 sizeof(g_pt_back) - n,
                                                 &got) != AEAD_OK) {
            aead_chacha20_poly1305_stream_clear(&st);
            return 0u;
        }
        pos += frags[f];
        n += got;
    }
    if (aead_chacha20_poly1305_stream_final_decrypt(&st, g_pt_back + n,
                                                    sizeof(g_pt_back) - n,
                                                    &got, g_tag_ref,
                                                    16u) != AEAD_OK) {
        aead_chacha20_poly1305_stream_clear(&st);
        return 0u;
    }
    n += got;
    aead_chacha20_poly1305_stream_clear(&st);
    *ok = 1;
    return n;
}

/* One mode under test: AEAD_MODE_NONE selects ChaCha20/XChaCha20-Poly1305
 * (the nonce length picks the variant), otherwise an aead_key-based mode. */
typedef struct frag_spec {
    const char *name;
    aead_mode   mode;
    aead_cipher cipher;
    const uint8_t *nonce;
    size_t      nonce_len;
} frag_spec;

static size_t seal_with(const frag_spec *sp, size_t len, const size_t *frags,
                        size_t nf, int *ok)
{
    if (sp->mode == AEAD_MODE_NONE) {
        return ccp_seal(sp->nonce, sp->nonce_len, len, frags, nf, ok);
    }
    return any_seal(sp->mode, sp->cipher, len, frags, nf, ok);
}

static size_t open_with(const frag_spec *sp, size_t ct_len,
                        const size_t *frags, size_t nf, int *ok)
{
    if (sp->mode == AEAD_MODE_NONE) {
        return ccp_open(sp->nonce, sp->nonce_len, ct_len, frags, nf, ok);
    }
    return any_open(sp->mode, sp->cipher, ct_len, frags, nf, ok);
}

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
            }
        }
    }
    (void)bad;
    return 0;
}

static int run_mode(const frag_spec *sp)
{
    size_t li;
    int b;
    int bad = 0;

    for (b = 0; b < (int)AEAD_BACKEND_COUNT; b++) {
        aead_backend be = (aead_backend)b;

        if (aead_backend_compiled(be) == 0
            || aead_backend_available(be) == 0) {
            continue;
        }
        if (aead_backend_force(be) != AEAD_OK) {
            continue;
        }
        for (li = 0u; li < sizeof(g_lens) / sizeof(g_lens[0]); li++) {
            bad += run_one(sp, g_lens[li]);
        }
    }
    return bad;
}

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
