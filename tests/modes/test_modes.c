/*
 * test_modes.c -- key setup, streaming modes, one-shot wrappers and PKCS#7.
 *
 * Everything here goes through the PUBLIC headers only.  Expected values are
 * decoded from tests/vectors/kat_aes.h (NIST SP 800-38A Appendix F),
 * tests/vectors/kat_sm4.h (GB/T 32907-2016, RFC 8998) and
 * tests/modes/sm4_mode_vectors.h (SM4 CBC/CFB128/OFB/CTR, generated with the
 * OpenSSL oracle; see that file for provenance).
 *
 * Coverage:
 *   - aead_key_init eager constants: H = E(K,0), L_* = dbl(H), L_$ = dbl(L_*),
 *     K1/K2 for AES and SM4, and the documented failure paths,
 *   - NIST SP 800-38A ECB/CBC/CFB128/OFB/CTR for AES-128/192/256, one-shot
 *     and streaming, encrypt and decrypt,
 *   - SM4 ECB/CBC/CFB128/OFB/CTR against independently generated vectors,
 *   - segmentation invariance: the same plaintext split in many ways must give
 *     byte-identical output to a single call (the core requirement),
 *   - PKCS#7: every residual length, tamper detection, failure semantics,
 *   - in-place == out-of-place,
 *   - error paths: NULL, zero length, out_cap too small, partial overlap,
 *     wrong IV length, wrong mode, CTR counter exhaustion.
 */
#include "hexio.h"
#include "runner.h"

#include <aead/aead.h>

#include "vectors/kat_aes.h"
#include "vectors/kat_sm4.h"
#include "sm4_mode_vectors.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define MAXB 256u
/* Block modes can emit 16 bytes from a 1-byte fragment, so fragment buffers
 * carry a full block of slack over the message length. */
#define FBUF (MAXB + 64u)

static size_t dec(const char *hex, uint8_t *buf, size_t cap)
{
    size_t n = 0u;

    if (hex == NULL || hex[0] == '\0') {
        return 0u;
    }
    if (aead_hex_decode(hex, buf, cap, &n) != 0) {
        return (size_t)-1;
    }
    return n;
}

static int has_prefix(const char *s, const char *p)
{
    return s != NULL && strncmp(s, p, strlen(p)) == 0;
}

/* ------------------------------------------------------------------ */
/* Key setup                                                           */
/* ------------------------------------------------------------------ */

/* dbl() in GF(2^128), SP 800-38B convention (reference implementation). */
static void ref_dbl(uint8_t out[16], const uint8_t in[16])
{
    uint8_t msb = (uint8_t)(in[0] >> 7);
    unsigned i;

    for (i = 0u; i + 1u < 16u; i++) {
        out[i] = (uint8_t)((in[i] << 1) | (uint8_t)(in[i + 1u] >> 7));
    }
    out[15] = (uint8_t)(in[15] << 1);
    if (msb != 0u) {
        out[15] ^= 0x87u;
    }
}

AEAD_TEST(modes_key_init_eager_constants)
{
    static const aead_cipher ciphers[4] = {
        AEAD_CIPHER_AES_128, AEAD_CIPHER_AES_192,
        AEAD_CIPHER_AES_256, AEAD_CIPHER_SM4
    };
    static const size_t lens[4] = { 16u, 24u, 32u, 16u };
    unsigned c;

    for (c = 0u; c < 4u; c++) {
        aead_key k;
        aead_key k2;
        uint8_t raw[32];
        uint8_t h[16];
        uint8_t lstar[16];
        uint8_t ldol[16];
        uint8_t zero[16];
        uint8_t enc[16];
        size_t i;
        aead_status st;

        for (i = 0u; i < sizeof(raw); i++) {
            raw[i] = (uint8_t)(i * 7u + 3u);
        }
        memset(zero, 0, sizeof(zero));

        st = aead_key_init(&k, ciphers[c], raw, lens[c]);
        AEAD_CHECK_MSG(st == AEAD_OK, aead_cipher_name(ciphers[c]));
        AEAD_CHECK_EQ_U64((uint64_t)aead_key_cipher(&k),
                          (uint64_t)ciphers[c]);
        /*
         * aead_key_init() latches the BEST backend for this CPU, or the one
         * forced through aead_backend_force() / AEAD_FORCE_BACKEND, never SOFT
         * by default.  The eager constants below must therefore be produced by
         * whatever kernel was selected -- that is the property under test (a
         * backend whose H disagrees with the portable one is broken).  Assert
         * the contract, not a particular id.
         */
        {
            aead_backend forced = aead_backend_forced();
            aead_backend want = (forced != AEAD_BACKEND_AUTO)
                                ? forced : aead_backend_best();

            AEAD_CHECK_EQ_U64((uint64_t)aead_key_backend(&k), (uint64_t)want);
        }
        AEAD_CHECK(aead_backend_available(aead_key_backend(&k)));
        AEAD_CHECK(aead_key_rounds(&k) ==
                   (ciphers[c] == AEAD_CIPHER_SM4
                        ? (unsigned)AEAD_SM4_ROUNDS
                        : lens[c] / 4u + 6u));

        /* H must equal E(K, 0^128).  ECB-encrypt one all-zero block through
         * the public mode API (that IS E(K, 0^128)) and compare with the
         * stored constant. */
        {
            size_t enc_len = 0u;

            st = aead_mode_oneshot(AEAD_MODE_ECB, AEAD_ENCRYPT, &k, NULL, 0u,
                                   zero, 16u, enc, sizeof(enc), &enc_len,
                                   AEAD_FLAG_NO_PADDING);
            AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
            AEAD_CHECK_EQ_U64(enc_len, 16u);
        }
        memcpy(h, k.opaque + 256, 16u);
        AEAD_CHECK_EQ_MEM(h, enc, 16u);

        /* L_* = dbl(H), L_$ = dbl(L_*), and K1/K2 must be the same values. */
        ref_dbl(lstar, h);
        ref_dbl(ldol, lstar);
        AEAD_CHECK_EQ_MEM(k.opaque + 272, lstar, 16u);
        AEAD_CHECK_EQ_MEM(k.opaque + 288, ldol, 16u);
        AEAD_CHECK_EQ_MEM(k.opaque + 304, lstar, 16u);
        AEAD_CHECK_EQ_MEM(k.opaque + 320, ldol, 16u);

        /*
         * Eager, not lazy: initialising a DIFFERENT buffer with the same key
         * must produce a byte-identical context and must not mutate the first
         * one.  A lazy implementation fails this as soon as the first context
         * is used, because the constants would be filled on first use.
         */
        {
            aead_key k3;
            uint8_t snapshot[AEAD_KEY_BYTES];

            memcpy(k2.opaque, k.opaque, AEAD_KEY_BYTES);
            memcpy(snapshot, k.opaque, AEAD_KEY_BYTES);
            st = aead_key_init(&k3, ciphers[c], raw, lens[c]);
            AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
            AEAD_CHECK_EQ_MEM(snapshot, k.opaque, AEAD_KEY_BYTES);
            AEAD_CHECK_EQ_MEM(k3.opaque, k2.opaque, AEAD_KEY_BYTES);
            aead_key_clear(&k3);
        }
        aead_key_clear(&k);
        aead_key_clear(&k2);
    }
}

AEAD_TEST(modes_key_init_errors)
{
    aead_key k;
    uint8_t raw[32];
    size_t i;

    memset(raw, 0x5a, sizeof(raw));

    AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(NULL, AEAD_CIPHER_AES_128,
                                              raw, 16u),
                      (uint64_t)AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&k, AEAD_CIPHER_AES_128,
                                              NULL, 16u),
                      (uint64_t)AEAD_ERR_NULL_PTR);

    /* ChaCha20 has no schedule. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&k, AEAD_CIPHER_CHACHA20,
                                              raw, 32u),
                      (uint64_t)AEAD_ERR_INVALID_ARG);
    /* NONE and out-of-range ids are rejected the same way. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&k, AEAD_CIPHER_NONE,
                                              raw, 16u),
                      (uint64_t)AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&k, AEAD_CIPHER_COUNT,
                                              raw, 16u),
                      (uint64_t)AEAD_ERR_INVALID_ARG);

    /* Bad key lengths.  Note AES accepts 16/24/32 for any of the three
     * aead_cipher ids (aead_cipher_key_len_ok is deliberately per-algorithm,
     * not per-id), so only genuinely invalid lengths are errors. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&k, AEAD_CIPHER_AES_128,
                                              raw, 15u),
                      (uint64_t)AEAD_ERR_KEY_LEN);
    AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&k, AEAD_CIPHER_AES_256,
                                              raw, 20u),
                      (uint64_t)AEAD_ERR_KEY_LEN);
    AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&k, AEAD_CIPHER_SM4,
                                              raw, 24u),
                      (uint64_t)AEAD_ERR_KEY_LEN);
    /* AES-256 with a 16-byte key is accepted: the schedule follows key_len. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&k, AEAD_CIPHER_AES_256,
                                              raw, 16u),
                      (uint64_t)AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_key_rounds(&k), 10u);

    /* A failure zeroises the whole context. */
    memset(&k, 0xAA, sizeof(k));
    AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&k, AEAD_CIPHER_AES_128,
                                              raw, 7u),
                      (uint64_t)AEAD_ERR_KEY_LEN);
    for (i = 0u; i < AEAD_KEY_BYTES; i++) {
        AEAD_CHECK(k.opaque[i] == 0u);
    }

    /*
     * An explicit backend that this build does not contain is reported, not
     * ignored.  Pick one that is absent by construction rather than one that
     * happens to be missing today: NEON is AArch64-only and GFNI is x86-only,
     * so exactly one of them is always absent on any single target.
     */
    {
#if defined(AEAD_ARCH_X86_64)
        const aead_backend absent = AEAD_BACKEND_NEON;
#else
        const aead_backend absent = AEAD_BACKEND_GFNI;
#endif

        AEAD_CHECK_MSG(aead_backend_compiled(absent) == 0,
                       "the chosen backend must be absent in this build");
        memset(&k, 0xAA, sizeof(k));
        AEAD_CHECK_EQ_U64((uint64_t)aead_key_init_ex(&k, AEAD_CIPHER_AES_128,
                                                     raw, 16u, absent),
                          (uint64_t)AEAD_ERR_NOT_SUPPORTED);
        for (i = 0u; i < AEAD_KEY_BYTES; i++) {
            AEAD_CHECK(k.opaque[i] == 0u);
        }
    }

    /*
     * And a backend that IS compiled in but that this CPU cannot run must be
     * refused with BACKEND_UNAVAILABLE (a distinct error: D6 distinguishes
     * "not in this build" from "not on this CPU").  On a CPU that runs every
     * compiled backend there is nothing to check here, so the branch is
     * conditional.
     */
    {
        static const aead_backend ids[] = {
            AEAD_BACKEND_AESNI, AEAD_BACKEND_AVX2, AEAD_BACKEND_VAES,
            AEAD_BACKEND_AVX512, AEAD_BACKEND_GFNI, AEAD_BACKEND_NEON
        };
        size_t j;

        for (j = 0u; j < sizeof(ids) / sizeof(ids[0]); j++) {
            if (!aead_backend_compiled(ids[j]) ||
                aead_backend_available(ids[j])) {
                continue;
            }
            memset(&k, 0xAA, sizeof(k));
            AEAD_CHECK_EQ_U64(
                (uint64_t)aead_key_init_ex(&k, AEAD_CIPHER_AES_128, raw, 16u,
                                           ids[j]),
                (uint64_t)AEAD_ERR_BACKEND_UNAVAILABLE);
            for (i = 0u; i < AEAD_KEY_BYTES; i++) {
                AEAD_CHECK(k.opaque[i] == 0u);
            }
        }
    }

    /* Introspection on an uninitialised context never faults. */
    memset(&k, 0, sizeof(k));
    AEAD_CHECK_EQ_U64((uint64_t)aead_key_cipher(&k), (uint64_t)AEAD_CIPHER_NONE);
    AEAD_CHECK_EQ_U64((uint64_t)aead_key_backend(&k),
                      (uint64_t)AEAD_BACKEND_AUTO);
    AEAD_CHECK_EQ_U64(aead_key_rounds(&k), 0u);
    aead_key_clear(&k);
    aead_key_clear(NULL);
}

/* ------------------------------------------------------------------ */
/* NIST SP 800-38A: ECB / CBC / CFB128 / OFB / CTR                     */
/* ------------------------------------------------------------------ */

static aead_cipher cipher_from_id(const char *id)
{
    if (strstr(id, "AES128") != NULL || strstr(id, "AES-128") != NULL) {
        return AEAD_CIPHER_AES_128;
    }
    if (strstr(id, "AES192") != NULL || strstr(id, "AES-192") != NULL) {
        return AEAD_CIPHER_AES_192;
    }
    if (strstr(id, "AES256") != NULL || strstr(id, "AES-256") != NULL) {
        return AEAD_CIPHER_AES_256;
    }
    return AEAD_CIPHER_NONE;
}

AEAD_TEST(modes_sp800_38a_oneshot)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_AES_COUNT; i++) {
        const kat_aes_t *v = &kat_aes[i];
        uint8_t key[32];
        uint8_t iv[16];
        uint8_t pt[MAXB];
        uint8_t want[MAXB];
        uint8_t got[FBUF];
        uint8_t back[FBUF];
        aead_key k;
        aead_cipher cipher;
        size_t klen;
        size_t ivlen;
        size_t len;
        size_t out_len = 0u;
        aead_status st;

        if (!has_prefix(v->extra, "ECB") && !has_prefix(v->extra, "CBC") &&
            !has_prefix(v->extra, "CFB128") && !has_prefix(v->extra, "OFB") &&
            !has_prefix(v->extra, "CTR")) {
            continue;
        }
        /* The FIPS-197 Appendix C single-block vectors are not SP 800-38A
         * mode vectors; they are covered by tests/soft/test_aes_soft.c. */
        if (strstr(v->extra, "single block") != NULL) {
            continue;
        }
        cipher = cipher_from_id(v->id);
        AEAD_CHECK_MSG(cipher != AEAD_CIPHER_NONE, v->id);
        klen = dec(v->key, key, sizeof(key));
        ivlen = dec(v->iv, iv, sizeof(iv));
        len = dec(v->pt, pt, sizeof(pt));
        AEAD_CHECK_MSG(len != (size_t)-1, v->id);
        AEAD_CHECK_MSG(dec(v->ct, want, sizeof(want)) == len, v->id);
        AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&k, cipher, key, klen),
                          (uint64_t)AEAD_OK);

        if (has_prefix(v->extra, "ECB")) {
            ivlen = 0u;
            st = aead_mode_oneshot(AEAD_MODE_ECB, AEAD_ENCRYPT, &k,
                                   NULL, 0u, pt, len, got, sizeof(got),
                                   &out_len, AEAD_FLAG_NO_PADDING);
            AEAD_CHECK_MSG(st == AEAD_OK, v->id);
            AEAD_CHECK_EQ_U64(out_len, len);
            AEAD_CHECK_EQ_MEM(got, want, len);

            st = aead_mode_oneshot(AEAD_MODE_ECB, AEAD_DECRYPT, &k,
                                   NULL, 0u, want, len, back, sizeof(back),
                                   &out_len, AEAD_FLAG_NO_PADDING);
            AEAD_CHECK_MSG(st == AEAD_OK, v->id);
            AEAD_CHECK_EQ_MEM(back, pt, len);
        } else if (has_prefix(v->extra, "CBC")) {
            st = aead_mode_oneshot(AEAD_MODE_CBC, AEAD_ENCRYPT, &k,
                                   iv, ivlen, pt, len, got, sizeof(got),
                                   &out_len, AEAD_FLAG_NO_PADDING);
            AEAD_CHECK_MSG(st == AEAD_OK, v->id);
            AEAD_CHECK_EQ_MEM(got, want, len);

            st = aead_mode_oneshot(AEAD_MODE_CBC, AEAD_DECRYPT, &k,
                                   iv, ivlen, want, len, back, sizeof(back),
                                   &out_len, AEAD_FLAG_NO_PADDING);
            AEAD_CHECK_MSG(st == AEAD_OK, v->id);
            AEAD_CHECK_EQ_MEM(back, pt, len);
        } else if (has_prefix(v->extra, "CFB128")) {
            st = aead_cfb128_encrypt(&k, iv, ivlen, pt, len, got, sizeof(got),
                                     &out_len);
            AEAD_CHECK_MSG(st == AEAD_OK, v->id);
            AEAD_CHECK_EQ_MEM(got, want, len);

            st = aead_cfb128_decrypt(&k, iv, ivlen, want, len, back,
                                     sizeof(back), &out_len);
            AEAD_CHECK_MSG(st == AEAD_OK, v->id);
            AEAD_CHECK_EQ_MEM(back, pt, len);
        } else if (has_prefix(v->extra, "OFB")) {
            st = aead_ofb_crypt(&k, iv, ivlen, pt, len, got, sizeof(got),
                                &out_len);
            AEAD_CHECK_MSG(st == AEAD_OK, v->id);
            AEAD_CHECK_EQ_MEM(got, want, len);
        } else {
            st = aead_ctr_crypt(&k, iv, ivlen, pt, len, got, sizeof(got),
                                &out_len);
            AEAD_CHECK_MSG(st == AEAD_OK, v->id);
            AEAD_CHECK_EQ_MEM(got, want, len);

            /* CTR is its own inverse. */
            st = aead_ctr_crypt(&k, iv, ivlen, want, len, back, sizeof(back),
                                &out_len);
            AEAD_CHECK_MSG(st == AEAD_OK, v->id);
            AEAD_CHECK_EQ_MEM(back, pt, len);
        }
        aead_key_clear(&k);
        checked++;
    }
    /* 5 modes x 3 key sizes = 15 SP 800-38A vectors. */
    AEAD_CHECK_EQ_U64(checked, 15);
}

/* ------------------------------------------------------------------ */
/* SM4: every mode against independently generated vectors             */
/* ------------------------------------------------------------------ */

static aead_mode sm4_mode_from_name(const char *name)
{
    if (strcmp(name, "sm4-ecb") == 0) {
        return AEAD_MODE_ECB;
    }
    if (strcmp(name, "sm4-cbc") == 0) {
        return AEAD_MODE_CBC;
    }
    if (strcmp(name, "sm4-cfb128") == 0) {
        return AEAD_MODE_CFB128;
    }
    if (strcmp(name, "sm4-ofb") == 0) {
        return AEAD_MODE_OFB;
    }
    if (strcmp(name, "sm4-ctr") == 0) {
        return AEAD_MODE_CTR;
    }
    return AEAD_MODE_NONE;
}

AEAD_TEST(modes_sm4_all_modes)
{
    int i;
    int checked = 0;

    for (i = 0; i < SM4_MODE_VEC_COUNT; i++) {
        const sm4_mode_vec *v = &g_sm4_mode_vec[i];
        uint8_t key[16];
        uint8_t iv[16];
        uint8_t pt[FBUF];
        uint8_t want[FBUF];
        uint8_t got[FBUF];
        uint8_t back[FBUF];
        aead_key k;
        aead_mode mode = sm4_mode_from_name(v->mode);
        size_t len = (size_t)v->len;
        size_t ivlen;
        size_t out_len = 0u;
        aead_status st;
        const uint8_t *ivp;

        AEAD_CHECK_MSG(mode != AEAD_MODE_NONE, v->mode);
        AEAD_CHECK_EQ_U64(dec(v->key, key, sizeof(key)), 16u);
        ivlen = dec(v->iv, iv, sizeof(iv));
        AEAD_CHECK_EQ_U64(dec(v->pt, pt, sizeof(pt)), len);
        AEAD_CHECK_EQ_U64(dec(v->ct, want, sizeof(want)), len);
        ivp = (mode == AEAD_MODE_ECB) ? NULL : iv;

        AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&k, AEAD_CIPHER_SM4, key, 16u),
                          (uint64_t)AEAD_OK);

        /* ECB and CBC are padded by default, so use NO_PADDING for the KAT
         * comparison and check the padding separately below. */
        st = aead_mode_oneshot(mode, AEAD_ENCRYPT, &k, ivp, ivlen, pt, len,
                               got, sizeof(got), &out_len,
                               AEAD_FLAG_NO_PADDING);
        AEAD_CHECK_MSG(st == AEAD_OK, v->mode);
        AEAD_CHECK_EQ_U64(out_len, len);
        AEAD_CHECK_EQ_MEM(got, want, len);

        if (mode == AEAD_MODE_CFB128 || mode == AEAD_MODE_CTR ||
            mode == AEAD_MODE_OFB) {
            st = aead_mode_oneshot(mode, AEAD_DECRYPT, &k, ivp, ivlen,
                                   want, len, back, sizeof(back), &out_len,
                                   AEAD_FLAG_NONE);
        } else {
            st = aead_mode_oneshot(mode, AEAD_DECRYPT, &k, ivp, ivlen,
                                   want, len, back, sizeof(back), &out_len,
                                   AEAD_FLAG_NO_PADDING);
        }
        AEAD_CHECK_MSG(st == AEAD_OK, v->mode);
        AEAD_CHECK_EQ_U64(out_len, len);
        AEAD_CHECK_EQ_MEM(back, pt, len);

        /*
         * The same message pushed through the streaming API in 5-byte
         * fragments must give the same bytes.  This is where a mode that
         * loses its feedback position between calls is caught.
         */
        {
            aead_stream_ctx sc;
            size_t off = 0u;
            size_t produced = 0u;

            st = aead_stream_init_encrypt(&sc, &k, mode, ivp, ivlen,
                                          AEAD_FLAG_NO_PADDING);
            AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
            while (off < len) {
                size_t take = (len - off < 5u) ? len - off : 5u;
                size_t n = 0u;

                st = aead_stream_update(&sc, pt + off, take,
                                        got + produced,
                                        sizeof(got) - produced, &n);
                AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
                produced += n;
                off += take;
            }
            {
                size_t n = 0u;

                st = aead_stream_final(&sc, got + produced,
                                       sizeof(got) - produced, &n);
                AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
                produced += n;
            }
            AEAD_CHECK_EQ_U64(produced, len);
            AEAD_CHECK_EQ_MEM(got, want, len);
            aead_stream_clear(&sc);
        }

        aead_key_clear(&k);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, SM4_MODE_VEC_COUNT);
}

/* ------------------------------------------------------------------ */
/* Segmentation invariance -- the core requirement                     */
/* ------------------------------------------------------------------ */

/*
 * Fragment plans.  A chunk of 0 means "rest of the message".  Between them they
 * cover: 1-byte at a time, a 7/13/remainder split, block-aligned, one big
 * chunk, a 2-byte trickle, an awkward 3/5/1/17 pattern and 15/1 alternation.
 */
typedef struct plan {
    const char *name;
    size_t chunks[24];
} plan;

static const plan g_plans[] = {
    { "single",            { 0u } },
    { "1+1+...",           { 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
                             1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
                             1u, 1u, 1u, 1u } },
    { "7+13+rest",         { 7u, 13u, 0u } },
    { "16+16+rest",        { 16u, 16u, 0u } },
    { "2-byte trickle",    { 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
                             2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
                             2u, 2u, 2u, 2u } },
    { "3+5+1+17+rest",     { 3u, 5u, 1u, 17u, 0u } },
    { "15+1+15+1+rest",    { 15u, 1u, 15u, 1u, 0u } }
};

#define PLAN_COUNT ((int)(sizeof(g_plans) / sizeof(g_plans[0])))

/*
 * Feed `len` bytes through `sc`, cycling through `p`'s chunk list until the
 * message is exhausted (a chunk of 0 means "the rest of the message"), then
 * call final().  Every update() output is appended to `out`.
 */
static size_t drive(aead_stream_ctx *sc, const plan *p, const uint8_t *in,
                    size_t len, uint8_t *out, size_t cap,
                    aead_status *st_out)
{
    size_t off = 0u;
    size_t produced = 0u;
    size_t ci = 0u;
    aead_status st = AEAD_OK;

    while (off < len) {
        size_t take = p->chunks[ci];
        size_t got = 0u;

        if (take == 0u || take > len - off) {
            take = len - off;
        }
        st = aead_stream_update(sc, in + off, take, out + produced,
                                cap - produced, &got);
        if (st != AEAD_OK) {
            break;
        }
        produced += got;
        off += take;
        if (p->chunks[ci] == 0u) {
            break;
        }
        ci++;
        if (ci >= 24u) {
            ci = 0u; /* cycle */
        }
    }
    if (st == AEAD_OK) {
        size_t tail = 0u;

        st = aead_stream_final(sc, out + produced, cap - produced, &tail);
        produced += tail;
    }
    *st_out = st;
    return produced;
}

AEAD_TEST(modes_segmentation_invariance)
{
    static const aead_mode modes[5] = {
        AEAD_MODE_ECB, AEAD_MODE_CBC, AEAD_MODE_CFB128,
        AEAD_MODE_OFB, AEAD_MODE_CTR
    };
    static const aead_cipher ciphers[3] = {
        AEAD_CIPHER_AES_128, AEAD_CIPHER_AES_192, AEAD_CIPHER_AES_256
    };
    static const size_t lens[6] = { 1000u, 1u, 15u, 16u, 17u, 33u };
    unsigned mi;
    unsigned ci;
    unsigned li;
    int checks = 0;

    for (mi = 0u; mi < 5u; mi++) {
        for (ci = 0u; ci < 3u; ci++) {
            uint8_t key[32];
            uint8_t iv[16];
            uint8_t msg[1024];
            uint8_t one[FBUF + 1024u];
            uint8_t frag[FBUF + 1024u];
            aead_key k;
            size_t klen = (ciphers[ci] == AEAD_CIPHER_AES_128) ? 16u
                        : (ciphers[ci] == AEAD_CIPHER_AES_192) ? 24u : 32u;
            size_t i;
            int pi;
            const uint8_t *ivp = (modes[mi] == AEAD_MODE_ECB) ? NULL : iv;
            size_t ivl = (modes[mi] == AEAD_MODE_ECB) ? 0u : 16u;

            for (i = 0u; i < klen; i++) {
                key[i] = (uint8_t)(i + 0x11u);
            }
            for (i = 0u; i < 16u; i++) {
                iv[i] = (uint8_t)(i * 3u + 1u);
            }
            for (i = 0u; i < sizeof(msg); i++) {
                msg[i] = (uint8_t)(i * 31u + 7u);
            }
            AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&k, ciphers[ci], key,
                                                      klen),
                              (uint64_t)AEAD_OK);

            for (li = 0u; li < 6u; li++) {
                size_t len = lens[li];
                aead_stream_ctx sc;
                aead_status st;
                size_t n;

                /* Reference: one update() for everything, then final(). */
                st = aead_stream_init_encrypt(&sc, &k, modes[mi], ivp, ivl,
                                              AEAD_FLAG_NONE);
                AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
                AEAD_CHECK_EQ_U64((uint64_t)aead_stream_update(&sc, msg, len,
                                                               one, sizeof(one),
                                                               &n),
                                  (uint64_t)AEAD_OK);
                {
                    size_t tail = 0u;

                    st = aead_stream_final(&sc, one + n, sizeof(one) - n,
                                           &tail);
                    AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
                    n += tail;
                }
                aead_stream_clear(&sc);

                for (pi = 0; pi < PLAN_COUNT; pi++) {
                    size_t got;

                    st = aead_stream_init_encrypt(&sc, &k, modes[mi], ivp, ivl,
                                                  AEAD_FLAG_NONE);
                    AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
                    got = drive(&sc, &g_plans[pi], msg, len, frag,
                                sizeof(frag), &st);
                    AEAD_CHECK_MSG(st == AEAD_OK, g_plans[pi].name);
                    AEAD_CHECK_EQ_U64(got, n);
                    AEAD_CHECK_MSG(memcmp(frag, one, n) == 0,
                                   g_plans[pi].name);
                    aead_stream_clear(&sc);
                    checks++;
                }

                /* Decrypt direction: fragment the ciphertext in 3-byte pieces
                 * and require the original plaintext back. */
                {
                    size_t clen = n;
                    size_t total = 0u;
                    size_t chunk;
                    size_t tail = 0u;

                    st = aead_stream_init_decrypt(&sc, &k, modes[mi], ivp, ivl,
                                                  AEAD_FLAG_NONE);
                    AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
                    for (chunk = 0u; chunk < clen; chunk += 3u) {
                        size_t take = (clen - chunk < 3u) ? clen - chunk : 3u;
                        size_t got = 0u;

                        st = aead_stream_update(&sc, one + chunk, take,
                                                frag + total,
                                                sizeof(frag) - total, &got);
                        AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
                        total += got;
                    }
                    st = aead_stream_final(&sc, frag + total,
                                           sizeof(frag) - total, &tail);
                    AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
                    total += tail;
                    AEAD_CHECK_EQ_U64(total, len);
                    AEAD_CHECK_EQ_MEM(frag, msg, len);
                    aead_stream_clear(&sc);
                }
            }
            aead_key_clear(&k);
        }
    }
    AEAD_CHECK(checks > 0);
}

/* ------------------------------------------------------------------ */
/* PKCS#7                                                              */
/* ------------------------------------------------------------------ */

AEAD_TEST(modes_pkcs7_roundtrip_all_residuals)
{
    uint8_t key[16];
    uint8_t iv[16];
    uint8_t msg[64];
    uint8_t ct[FBUF];
    uint8_t pt[FBUF];
    aead_key k;
    size_t len;
    size_t i;
    aead_mode m;

    for (i = 0u; i < 16u; i++) {
        key[i] = (uint8_t)(0x20u + i);
        iv[i] = (uint8_t)(0x40u + i);
    }
    for (i = 0u; i < sizeof(msg); i++) {
        msg[i] = (uint8_t)(i + 1u);
    }
    AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&k, AEAD_CIPHER_AES_128, key,
                                              16u),
                      (uint64_t)AEAD_OK);

    for (m = AEAD_MODE_ECB; m <= AEAD_MODE_CBC; m++) {
        const uint8_t *ivp = (m == AEAD_MODE_CBC) ? iv : NULL;
        size_t ivl = (m == AEAD_MODE_CBC) ? 16u : 0u;

        for (len = 0u; len <= 64u; len++) {
            size_t clen = 0u;
            size_t plen = 0u;
            size_t want = (len / 16u + 1u) * 16u;
            aead_status st;

            st = aead_mode_oneshot(m, AEAD_ENCRYPT, &k, ivp, ivl, msg, len,
                                   ct, sizeof(ct), &clen, AEAD_FLAG_NONE);
            AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
            AEAD_CHECK_EQ_U64(clen, want);

            st = aead_mode_oneshot(m, AEAD_DECRYPT, &k, ivp, ivl, ct, clen,
                                   pt, sizeof(pt), &plen, AEAD_FLAG_NONE);
            AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
            AEAD_CHECK_EQ_U64(plen, len);
            AEAD_CHECK_EQ_MEM(pt, msg, len);

            /* Flipping any padding byte must be an auth failure that wipes
             * the caller's output buffer. */
            {
                uint8_t bad[FBUF];
                uint8_t wipe[FBUF];
                size_t k2;

                memcpy(bad, ct, clen);
                bad[clen - 1u] = (uint8_t)(bad[clen - 1u] ^ 0x01u);
                memset(wipe, 0x5A, sizeof(wipe));
                st = aead_mode_oneshot(m, AEAD_DECRYPT, &k, ivp, ivl, bad, clen,
                                       wipe, sizeof(wipe), &plen,
                                       AEAD_FLAG_NONE);
                AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_ERR_AUTH_FAILED);
                for (k2 = 0u; k2 < sizeof(wipe); k2++) {
                    AEAD_CHECK(wipe[k2] == 0u);
                }
            }

            /*
             * A pad byte of 0 and of 17 are both malformed.  Flipping a
             * ciphertext bit would only RANDOMISE the pad byte, so the bad
             * block is built deliberately: encrypt a block whose last byte is
             * 0x00 / 0x11 with NO_PADDING and make it the final block.
             */
            {
                uint8_t bad[FBUF];
                uint8_t blk[16];
                uint8_t enc[16];
                size_t blen = 0u;
                size_t badlen;
                static const uint8_t bad_pad[2] = { 0u, 17u };
                unsigned bp;

                for (bp = 0u; bp < 2u; bp++) {
                    memcpy(blk, msg, 16u);
                    blk[15] = bad_pad[bp];
                    st = aead_mode_oneshot(m, AEAD_ENCRYPT, &k, ivp, ivl,
                                           blk, 16u, enc, sizeof(enc), &blen,
                                           AEAD_FLAG_NO_PADDING);
                    AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
                    AEAD_CHECK_EQ_U64(blen, 16u);

                    memcpy(bad, ct, clen);
                    memcpy(bad + clen - 16u, enc, 16u);
                    badlen = clen;
                    st = aead_mode_oneshot(m, AEAD_DECRYPT, &k, ivp, ivl,
                                           bad, badlen, pt, sizeof(pt), &plen,
                                           AEAD_FLAG_NONE);
                    AEAD_CHECK_EQ_U64((uint64_t)st,
                                      (uint64_t)AEAD_ERR_AUTH_FAILED);
                }
            }

            /* Truncating the ciphertext is also an auth failure, never a
             * short read. */
            if (clen > 16u) {
                st = aead_mode_oneshot(m, AEAD_DECRYPT, &k, ivp, ivl, ct,
                                       clen - 1u, pt, sizeof(pt), &plen,
                                       AEAD_FLAG_NONE);
                AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_ERR_AUTH_FAILED);
            }
        }
    }
    aead_key_clear(&k);
}

AEAD_TEST(modes_pkcs7_helpers)
{
    uint8_t buf[64];
    size_t out = 0u;
    size_t len;
    aead_status st;

    for (len = 0u; len <= 32u; len++) {
        size_t pad = aead_pkcs7_pad_len(len);

        AEAD_CHECK(pad >= 1u && pad <= 16u);
        AEAD_CHECK_EQ_U64((len + pad) % 16u, 0u);

        st = aead_pkcs7_pad(buf, sizeof(buf), len, &out);
        AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
        AEAD_CHECK_EQ_U64(out, len + pad);

        st = aead_pkcs7_unpad(buf, out, &out);
        AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
        AEAD_CHECK_EQ_U64(out, len);

        /* Too small a capacity must not write. */
        memset(buf, 0x7E, sizeof(buf));
        st = aead_pkcs7_pad(buf, len + pad - 1u, len, &out);
        AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_ERR_BUFFER_TOO_SMALL);
        AEAD_CHECK(buf[0] == 0x7Eu);
    }

    AEAD_CHECK_EQ_U64((uint64_t)aead_pkcs7_unpad(buf, 0u, &out),
                      (uint64_t)AEAD_ERR_AUTH_FAILED);
    AEAD_CHECK_EQ_U64((uint64_t)aead_pkcs7_unpad(NULL, 16u, &out),
                      (uint64_t)AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64((uint64_t)aead_pkcs7_unpad(buf, 16u, NULL),
                      (uint64_t)AEAD_ERR_NULL_PTR);
}

/* ------------------------------------------------------------------ */
/* In place                                                            */
/* ------------------------------------------------------------------ */

AEAD_TEST(modes_in_place_equals_out_of_place)
{
    static const aead_mode modes[5] = {
        AEAD_MODE_ECB, AEAD_MODE_CBC, AEAD_MODE_CFB128,
        AEAD_MODE_OFB, AEAD_MODE_CTR
    };
    static const size_t lens[3] = { 16u, 48u, 208u };
    uint8_t key[16];
    uint8_t iv[16];
    uint8_t msg[256];
    uint8_t oop[FBUF];
    uint8_t ip[FBUF];
    aead_key k;
    unsigned mi;
    size_t i;

    for (i = 0u; i < 16u; i++) {
        key[i] = (uint8_t)(0x90u + i);
        iv[i] = (uint8_t)(0x30u + i);
    }
    for (i = 0u; i < sizeof(msg); i++) {
        msg[i] = (uint8_t)(i * 13u + 5u);
    }
    AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&k, AEAD_CIPHER_AES_256, key,
                                              16u),
                      (uint64_t)AEAD_OK);

    for (mi = 0u; mi < 5u; mi++) {
        unsigned li;
        const uint8_t *ivp = (modes[mi] == AEAD_MODE_ECB) ? NULL : iv;
        size_t ivl = (modes[mi] == AEAD_MODE_ECB) ? 0u : 16u;

        for (li = 0u; li < 3u; li++) {
            aead_stream_ctx sc;
            size_t len = lens[li];
            size_t n1 = 0u;
            size_t n2 = 0u;
            size_t tail1 = 0u;
            size_t tail2 = 0u;
            size_t off;
            aead_status st;

            /* Reference: out of place, fragmented in 16-byte pieces. */
            st = aead_stream_init_encrypt(&sc, &k, modes[mi], ivp, ivl,
                                          AEAD_FLAG_NONE);
            AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
            for (off = 0u; off < len; off += 16u) {
                size_t take = (len - off < 16u) ? len - off : 16u;
                size_t got = 0u;

                st = aead_stream_update(&sc, msg + off, take,
                                        oop + n1, sizeof(oop) - n1, &got);
                AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
                n1 += got;
            }
            st = aead_stream_final(&sc, oop + n1, sizeof(oop) - n1, &tail1);
            AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
            n1 += tail1;
            aead_stream_clear(&sc);

            /*
             * Exact in-place (out == in, invariant I4) with the same 16-byte
             * fragmentation.  A fragment of at least one block never makes the
             * write reach past its own input, so this is the in-place pattern
             * the contract supports.
             */
            memcpy(ip, msg, len);
            st = aead_stream_init_encrypt(&sc, &k, modes[mi], ivp, ivl,
                                          AEAD_FLAG_NONE);
            AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
            for (off = 0u; off < len; off += 16u) {
                size_t take = (len - off < 16u) ? len - off : 16u;
                size_t got = 0u;

                st = aead_stream_update(&sc, ip + off, take, ip + off,
                                        sizeof(ip) - off, &got);
                AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
                n2 += got;
            }
            st = aead_stream_final(&sc, ip + n2, sizeof(ip) - n2, &tail2);
            AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
            n2 += tail2;
            aead_stream_clear(&sc);

            AEAD_CHECK_EQ_U64(n1, n2);
            AEAD_CHECK_EQ_MEM(ip, oop, n1);
        }
    }
    aead_key_clear(&k);
}

/*
 * Exact in-place (out == in, the same pointer) with fragments SMALLER than a
 * block.  The header says "in == out is supported" but also that partial
 * overlap is AEAD_ERR_OVERLAP.  A sub-block fragment that completes a carried
 * block needs 16 output bytes from a 1-byte input window, so the write would
 * land on the next fragment, which has not been read yet: that is a partial
 * overlap in disguise.  The only safe answers are (a) do the right thing or
 * (b) reject with AEAD_ERR_OVERLAP and leave the buffer untouched.
 *
 * This test accepts either, but forbids the third outcome the code used to
 * have: returning AEAD_OK and silently corrupting the message.
 */
AEAD_TEST(modes_in_place_subblock_fragments)
{
    static const aead_mode modes[2] = { AEAD_MODE_ECB, AEAD_MODE_CBC };
    static const size_t frags[3] = { 1u, 3u, 7u };
    static const size_t lens[3] = { 32u, 48u, 208u };
    uint8_t key[16];
    uint8_t iv[16];
    uint8_t msg[256];
    uint8_t oop[FBUF];
    uint8_t ip[FBUF];
    aead_key k;
    unsigned mi;
    unsigned fi;
    unsigned li;
    size_t i;

    for (i = 0u; i < 16u; i++) {
        key[i] = (uint8_t)(0x21u + i);
        iv[i] = (uint8_t)(0x51u + i);
    }
    for (i = 0u; i < sizeof(msg); i++) {
        msg[i] = (uint8_t)(i * 37u + 9u);
    }
    AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&k, AEAD_CIPHER_AES_128, key,
                                              16u),
                      (uint64_t)AEAD_OK);

    for (mi = 0u; mi < 2u; mi++) {
        const uint8_t *ivp = (modes[mi] == AEAD_MODE_ECB) ? NULL : iv;
        size_t ivl = (modes[mi] == AEAD_MODE_ECB) ? 0u : 16u;

        for (li = 0u; li < 3u; li++) {
            size_t len = lens[li];
            size_t n1 = 0u;
            size_t tail1 = 0u;
            aead_stream_ctx sc;
            aead_status st;

            /* Reference: one-shot, out of place. */
            st = aead_stream_init_encrypt(&sc, &k, modes[mi], ivp, ivl,
                                          AEAD_FLAG_NONE);
            AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
            st = aead_stream_update(&sc, msg, len, oop, sizeof(oop), &n1);
            AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
            st = aead_stream_final(&sc, oop + n1, sizeof(oop) - n1, &tail1);
            AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
            n1 += tail1;
            aead_stream_clear(&sc);

            for (fi = 0u; fi < 3u; fi++) {
                size_t frag = frags[fi];
                size_t off = 0u;
                size_t n2 = 0u;
                size_t tail2 = 0u;
                int rejected = 0;

                memcpy(ip, msg, len);
                st = aead_stream_init_encrypt(&sc, &k, modes[mi], ivp, ivl,
                                              AEAD_FLAG_NONE);
                AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
                while (off < len) {
                    size_t take = (len - off < frag) ? len - off : frag;
                    size_t got = 0u;

                    /* Exact aliasing: out is the very pointer handed in. */
                    st = aead_stream_update(&sc, ip + off, take, ip + off,
                                            sizeof(ip) - off, &got);
                    if (st == AEAD_ERR_OVERLAP) {
                        /*
                         * Refused, and the refusal must be clean: this call
                         * wrote nothing, so the whole buffer still holds the
                         * original plaintext.
                         */
                        AEAD_CHECK_EQ_U64(got, 0u);
                        AEAD_CHECK_EQ_MEM(ip, msg, len);
                        rejected = 1;
                        break;
                    }
                    AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
                    off += take;
                    n2 += got;
                }
                if (!rejected) {
                    st = aead_stream_final(&sc, ip + n2, sizeof(ip) - n2,
                                           &tail2);
                    AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
                    n2 += tail2;
                    /* Accepted => the output must be exactly right. */
                    AEAD_CHECK_EQ_U64(n1, n2);
                    AEAD_CHECK_EQ_MEM(ip, oop, n1);
                }
                aead_stream_clear(&sc);
            }
        }
    }
    aead_key_clear(&k);
}


/*
 * In-place DECRYPT with sub-block fragments.  This is a different hazard from
 * the encrypt case: a padded CBC/ECB decrypt holds one whole block back for
 * padding verification, so output lags input by a full block and an in-place
 * write can land on ciphertext that has not been consumed yet.
 *
 * Both aliasing patterns a caller can plausibly write are covered:
 *   - exact alias:  out == in == buf + off   (the header's "in == out")
 *   - one buffer:   out == buf + produced    (separate read/write cursors)
 *
 * For every update() call the whole buffer is snapshotted, so a rejected call
 * is proven to have written nothing.  Accepted runs must reproduce the
 * out-of-place plaintext exactly.  "AEAD_OK but wrong plaintext" is a failure.
 */
AEAD_TEST(modes_in_place_decrypt_subblock_fragments)
{
    static const size_t frags[5] = { 1u, 3u, 7u, 15u, 17u };
    static const aead_mode modes[2] = { AEAD_MODE_CBC, AEAD_MODE_ECB };
    static const uint32_t flag_sets[2] = { AEAD_FLAG_NONE,
                                           AEAD_FLAG_NO_PADDING };
    uint8_t key[16];
    uint8_t iv[16];
    uint8_t pt[64];
    uint8_t ct[FBUF];
    uint8_t ref[FBUF];
    uint8_t buf[FBUF];
    uint8_t snap[FBUF];
    aead_key k;
    unsigned mi;
    unsigned gi;
    unsigned fi;
    unsigned pi;
    size_t i;

    for (i = 0u; i < 16u; i++) {
        key[i] = (uint8_t)(0x21u + i);
        iv[i] = (uint8_t)(0x51u + i);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 37u + 9u);
    }
    AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&k, AEAD_CIPHER_AES_128, key,
                                              16u),
                      (uint64_t)AEAD_OK);

    for (mi = 0u; mi < 2u; mi++) {
        const uint8_t *ivp = (modes[mi] == AEAD_MODE_ECB) ? NULL : iv;
        size_t ivl = (modes[mi] == AEAD_MODE_ECB) ? 0u : 16u;

        for (gi = 0u; gi < 2u; gi++) {
            uint32_t flags = flag_sets[gi];

            for (fi = 0u; fi < 5u; fi++) {
                size_t frag = frags[fi];
                size_t len = 48u;
                size_t cn = 0u;
                size_t rn = 0u;
                size_t tail = 0u;
                size_t want;
                aead_stream_ctx sc;
                aead_status st;

                /* Ciphertext and the out-of-place plaintext reference. */
                st = aead_stream_init_encrypt(&sc, &k, modes[mi], ivp, ivl,
                                              flags);
                AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
                st = aead_stream_update(&sc, pt, len, ct, sizeof(ct), &cn);
                AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
                st = aead_stream_final(&sc, ct + cn, sizeof(ct) - cn, &tail);
                AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
                cn += tail;
                aead_stream_clear(&sc);

                st = aead_stream_init_decrypt(&sc, &k, modes[mi], ivp, ivl,
                                              flags);
                AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
                st = aead_stream_update(&sc, ct, cn, ref, sizeof(ref), &rn);
                AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
                st = aead_stream_final(&sc, ref + rn, sizeof(ref) - rn, &tail);
                AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
                rn += tail;
                want = rn;
                aead_stream_clear(&sc);

                for (pi = 0u; pi < 2u; pi++) {
                    size_t off = 0u;
                    size_t n = 0u;
                    size_t ftail = 0u;
                    int rejected = 0;

                    memcpy(buf, ct, cn);
                    st = aead_stream_init_decrypt(&sc, &k, modes[mi], ivp,
                                                  ivl, flags);
                    AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
                    while (off < cn) {
                        size_t take = (cn - off < frag) ? cn - off : frag;
                        size_t got = 0u;
                        uint8_t *dst = (pi == 0u) ? (buf + off) : (buf + n);

                        memcpy(snap, buf, sizeof(buf));
                        st = aead_stream_update(
                            &sc, buf + off, take, dst,
                            sizeof(buf) - (size_t)(dst - buf), &got);
                        if (st != AEAD_OK) {
                            /* A rejecting call must write nothing at all. */
                            AEAD_CHECK_EQ_MEM(snap, buf, sizeof(buf));
                            AEAD_CHECK_EQ_U64(got, 0u);
                            rejected = 1;
                            break;
                        }
                        off += take;
                        n += got;
                    }
                    if (!rejected) {
                        st = aead_stream_final(&sc, buf + n,
                                               sizeof(buf) - n, &ftail);
                        AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
                        n += ftail;
                        /* Accepted => exactly the reference plaintext. */
                        AEAD_CHECK_EQ_U64(n, want);
                        AEAD_CHECK_EQ_MEM(buf, ref, want);
                    }
                    aead_stream_clear(&sc);
                }
            }
        }
    }
    aead_key_clear(&k);
}

/*
 * Padded CBC/ECB decrypt across MULTIPLE update() calls.
 *
 * A padded block-mode decrypt holds one plaintext block back for padding
 * verification, so `hold` can still be populated when the next update() starts.
 * The bulk CBC kernel processes a whole buffer at once and knows nothing about
 * `hold`; if it is allowed to write while `hold` is pending, the held block's
 * plaintext lands after the bulk region instead of before it and the whole
 * message is permuted.  A single-update() test cannot see this: on the first
 * call `hold` is empty, so the one-block compensation is exactly right.
 *
 * Both halves of the contract are asserted per fragment:
 *   - the number of bytes promised by the capacity rule is what gets produced
 *     (stream_bytes_expected must account for the pending `hold`), and
 *   - the concatenated plaintext equals the original message.
 */
AEAD_TEST(modes_padded_decrypt_multiple_updates)
{
    /* 160 bytes of plaintext -> 176 bytes of ciphertext under PKCS#7. */
    enum { MSG = 160, CTMAX = 192 };
    /*
     * `out` is larger than CTMAX on purpose.  With capacity `blocks * 16 + 16`
     * the final fragment of the single-update case asks for exactly CTMAX bytes,
     * and on a stack layout where `out` happens to sit immediately after `ct`
     * the library's partial-overlap check sees two adjacent-but-distinct arrays
     * as an overlapping range and correctly returns AEAD_ERR_OVERLAP.  That is a
     * property of the TEST's stack layout, not of the library -- so give `out`
     * a gap from its neighbours rather than weakening the overlap rule.
     */
    uint8_t out[CTMAX + 64];
    /*
     * { n, f0..f4 }: n is the number of fragments, and the row has room for at
     * most five of them ([0] is the count).  The last row previously said `6u`
     * with only five sizes listed, so the loop read frag_sets[4][6] -- one
     * element past the row, into the next row's first entry.  On x86 that
     * happened to be 0 (a no-op extra fragment); on aarch64 it was garbage and
     * the call was rejected with AEAD_ERR_OVERLAP.  Five fragments summing to
     * 176 is what the row actually describes.
     */
    static const size_t frag_sets[5][6] = {
        { 1u, 176u,  0u,  0u,  0u,  0u },
        { 2u,  32u, 144u,  0u,  0u,  0u },
        { 3u,  48u,  48u,  80u,  0u,  0u },
        { 4u,   5u,  27u,  64u,  80u,  0u },
        { 5u,  16u,  16u,  32u,  48u,  64u }
    };
    static const aead_mode modes[2] = { AEAD_MODE_CBC, AEAD_MODE_ECB };
    uint8_t key[16];
    uint8_t iv[16];
    uint8_t pt[MSG];
    uint8_t ct[CTMAX];
    aead_key k;
    unsigned mi;
    unsigned fi;
    size_t i;

    for (i = 0u; i < 16u; i++) {
        key[i] = (uint8_t)(0x21u + i);
        iv[i] = (uint8_t)(0x51u + i);
    }
    for (i = 0u; i < (size_t)MSG; i++) {
        pt[i] = (uint8_t)(i * 37u + 9u);
    }
    AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&k, AEAD_CIPHER_AES_128, key,
                                              16u),
                      (uint64_t)AEAD_OK);

    for (mi = 0u; mi < 2u; mi++) {
        const uint8_t *ivp = (modes[mi] == AEAD_MODE_ECB) ? NULL : iv;
        size_t ivl = (modes[mi] == AEAD_MODE_ECB) ? 0u : 16u;
        size_t ct_len = 0u;
        size_t tail = 0u;
        aead_stream_ctx sc;

        /* Build the ciphertext in one shot. */
        AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init_encrypt(&sc, &k,
                                                             modes[mi], ivp,
                                                             ivl, 0u),
                          (uint64_t)AEAD_OK);
        AEAD_CHECK_EQ_U64((uint64_t)aead_stream_update(&sc, pt, MSG, ct,
                                                       sizeof(ct), &ct_len),
                          (uint64_t)AEAD_OK);
        AEAD_CHECK_EQ_U64((uint64_t)aead_stream_final(&sc, ct + ct_len,
                                                      sizeof(ct) - ct_len,
                                                      &tail),
                          (uint64_t)AEAD_OK);
        ct_len += tail;
        aead_stream_clear(&sc);
        AEAD_CHECK_EQ_U64(ct_len, (uint64_t)CTMAX - 16u);

        for (fi = 0u; fi < 5u; fi++) {
            size_t nfrag = frag_sets[fi][0];
            size_t pos = 0u;
            size_t produced = 0u;
            size_t f;

            AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init_decrypt(&sc, &k,
                                                                 modes[mi],
                                                                 ivp, ivl,
                                                                 0u),
                              (uint64_t)AEAD_OK);
            for (f = 0u; f < nfrag; f++) {
                size_t frag = frag_sets[fi][f + 1u];
                size_t blocks = frag / 16u;
                size_t got = 0u;
                size_t before = produced;

                /*
                 * Generous capacity (a whole block per block of input, plus
                 * the header's floor for sub-block fragments) so the round-trip
                 * itself always completes.  The capacity CONTRACT is exercised
                 * separately below.
                 */
                AEAD_CHECK_EQ_U64((uint64_t)aead_stream_update(&sc, ct + pos,
                                                               frag,
                                                               out + produced,
                                                               blocks * 16u
                                                                   + 16u,
                                                               &got),
                                  (uint64_t)AEAD_OK);
                pos += frag;
                produced += got;
                AEAD_CHECK(produced - before <= blocks * 16u + 16u);
            }

            tail = 0u;
            AEAD_CHECK_EQ_U64((uint64_t)aead_stream_final(&sc,
                                                          out + produced,
                                                          sizeof(out) - produced,
                                                          &tail),
                              (uint64_t)AEAD_OK);
            produced += tail;
            aead_stream_clear(&sc);

            /* The whole point: byte-identical plaintext, in the right order. */
            AEAD_CHECK_EQ_U64(produced, (uint64_t)MSG);
            AEAD_CHECK_EQ_MEM(out, pt, MSG);
        }
    }
    aead_key_clear(&k);
}

/*
 * Capacity contract for a padded decrypt whose second update() finds a `hold`
 * block pending.
 *
 * The documented rule is "out_cap >= len" for the header floor, and a padded
 * decrypt legitimately needs one extra block when it flushes a held block.  The
 * dangerous case is the opposite: an implementation that PROMISES `blocks * 16`
 * bytes but only RESERVES `blocks * 16 - 16` and then writes a full `blocks`
 * blocks overruns the caller's buffer by 16 bytes.
 *
 * So this test drives exactly that shape -- first call leaves `hold` populated,
 * second call is given `blocks * 16 - 16` bytes with a canary right after it --
 * and requires either a clean AEAD_ERR_BUFFER_TOO_SMALL (nothing written) or a
 * successful call that stays inside the buffer.  Silent corruption fails.
 */
AEAD_TEST(modes_padded_decrypt_capacity_contract)
{
    enum { MSG = 160, CTMAX = 192 };
    static const uint8_t CANARY = 0x5Au;
    uint8_t key[16];
    uint8_t iv[16];
    uint8_t pt[MSG];
    uint8_t ct[CTMAX];
    uint8_t out[CTMAX + 32];
    aead_key k;
    aead_stream_ctx sc;
    size_t i;
    size_t ct_len = 0u;
    size_t tail = 0u;
    size_t got = 0u;
    size_t cap;
    aead_status st;

    for (i = 0u; i < 16u; i++) {
        key[i] = (uint8_t)(0x31u + i);
        iv[i] = (uint8_t)(0x61u + i);
    }
    for (i = 0u; i < (size_t)MSG; i++) {
        pt[i] = (uint8_t)(i * 53u + 11u);
    }
    AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&k, AEAD_CIPHER_AES_128, key,
                                              16u),
                      (uint64_t)AEAD_OK);

    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init_encrypt(&sc, &k,
                                                         AEAD_MODE_CBC, iv,
                                                         16u, 0u),
                      (uint64_t)AEAD_OK);
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_update(&sc, pt, MSG, ct,
                                                   sizeof(ct), &ct_len),
                      (uint64_t)AEAD_OK);
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_final(&sc, ct + ct_len,
                                                  sizeof(ct) - ct_len, &tail),
                      (uint64_t)AEAD_OK);
    ct_len += tail;
    aead_stream_clear(&sc);

    /* First call: 3 ciphertext blocks, leaves one plaintext block in `hold`. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init_decrypt(&sc, &k,
                                                         AEAD_MODE_CBC, iv,
                                                         16u, 0u),
                      (uint64_t)AEAD_OK);
    memset(out, CANARY, sizeof(out));
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_update(&sc, ct, 48u, out,
                                                   48u, &got),
                      (uint64_t)AEAD_OK);
    AEAD_CHECK_EQ_U64(got, 32u);

    /*
     * Second call: 8 blocks, `hold` pending.  The header's hard floor is
     * `out_cap >= len` (128), and a padded decrypt that flushes `hold` needs a
     * full `blocks` blocks, i.e. exactly 128 -- so give exactly 128 and put a
     * canary at 128.  An implementation that reports one block more than it
     * reserved would write into the canary.
     */
    cap = 128u;
    memset(out + got, CANARY, sizeof(out) - got);
    st = aead_stream_update(&sc, ct + 48u, ct_len - 48u, out + got, cap, &tail);
    if (st == AEAD_OK) {
        AEAD_CHECK(tail <= cap);
        AEAD_CHECK_EQ_U64((uint64_t)out[got + cap], (uint64_t)CANARY);
    } else {
        /* The documented alternative: refuse and consume nothing. */
        AEAD_CHECK_EQ_U64((uint64_t)st,
                          (uint64_t)AEAD_ERR_BUFFER_TOO_SMALL);
        AEAD_CHECK_EQ_U64((uint64_t)tail, 0u);
    }
    aead_stream_clear(&sc);
    aead_key_clear(&k);
}

AEAD_TEST(modes_error_paths)
{
    uint8_t key[16];
    uint8_t iv[16];
    uint8_t buf[64];
    uint8_t out[64];
    aead_key k;
    aead_stream_ctx sc;
    size_t n = 1234u;
    aead_status st;
    size_t i;

    for (i = 0u; i < 16u; i++) {
        key[i] = (uint8_t)i;
        iv[i] = (uint8_t)(0xF0u + i);
    }
    memset(buf, 0x11, sizeof(buf));
    AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&k, AEAD_CIPHER_AES_128, key,
                                              16u),
                      (uint64_t)AEAD_OK);

    /* NULL context / key. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init(NULL, &k, AEAD_MODE_CBC,
                                                 AEAD_ENCRYPT, iv, 16u, 0u),
                      (uint64_t)AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init(&sc, NULL, AEAD_MODE_CBC,
                                                 AEAD_ENCRYPT, iv, 16u, 0u),
                      (uint64_t)AEAD_ERR_NULL_PTR);

    /* Unsupported modes. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init(&sc, &k, AEAD_MODE_XTS,
                                                 AEAD_ENCRYPT, iv, 16u, 0u),
                      (uint64_t)AEAD_ERR_NOT_SUPPORTED);
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init(&sc, &k, AEAD_MODE_GCM,
                                                 AEAD_ENCRYPT, iv, 16u, 0u),
                      (uint64_t)AEAD_ERR_NOT_SUPPORTED);
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init(&sc, &k, AEAD_MODE_NONE,
                                                 AEAD_ENCRYPT, iv, 16u, 0u),
                      (uint64_t)AEAD_ERR_NOT_SUPPORTED);

    /* Bad direction. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init(&sc, &k, AEAD_MODE_CBC,
                                                 (aead_dir)7, iv, 16u, 0u),
                      (uint64_t)AEAD_ERR_INVALID_ARG);

    /* IV rules: ECB rejects any IV, the others require exactly 16 bytes. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init(&sc, &k, AEAD_MODE_ECB,
                                                 AEAD_ENCRYPT, iv, 16u, 0u),
                      (uint64_t)AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init(&sc, &k, AEAD_MODE_ECB,
                                                 AEAD_ENCRYPT, NULL, 16u, 0u),
                      (uint64_t)AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init(&sc, &k, AEAD_MODE_CBC,
                                                 AEAD_ENCRYPT, iv, 15u, 0u),
                      (uint64_t)AEAD_ERR_NONCE_LEN);
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init(&sc, &k, AEAD_MODE_CBC,
                                                 AEAD_ENCRYPT, iv, 0u, 0u),
                      (uint64_t)AEAD_ERR_NONCE_LEN);
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init(&sc, &k, AEAD_MODE_CBC,
                                                 AEAD_ENCRYPT, NULL, 16u, 0u),
                      (uint64_t)AEAD_ERR_NULL_PTR);

    /* Unknown flag bits are rejected, as is CTR_LOW32 outside CTR. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init(&sc, &k, AEAD_MODE_CBC,
                                                 AEAD_ENCRYPT, iv, 16u,
                                                 0x100u),
                      (uint64_t)AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init(&sc, &k, AEAD_MODE_CBC,
                                                 AEAD_ENCRYPT, iv, 16u,
                                                 AEAD_FLAG_CTR_LOW32),
                      (uint64_t)AEAD_ERR_INVALID_ARG);

    /* update() argument validation. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init_encrypt(&sc, &k, AEAD_MODE_CTR,
                                                         iv, 16u, 0u),
                      (uint64_t)AEAD_OK);
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_update(NULL, buf, 16u, out,
                                                   sizeof(out), &n),
                      (uint64_t)AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_update(&sc, buf, 16u, out,
                                                   sizeof(out), NULL),
                      (uint64_t)AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_update(&sc, NULL, 16u, out,
                                                   sizeof(out), &n),
                      (uint64_t)AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_update(&sc, buf, 16u, NULL,
                                                   sizeof(out), &n),
                      (uint64_t)AEAD_ERR_NULL_PTR);

    /* out_cap < len: BUFFER_TOO_SMALL and nothing written. */
    memset(out, 0x5A, sizeof(out));
    n = 999u;
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_update(&sc, buf, 32u, out, 31u, &n),
                      (uint64_t)AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK_EQ_U64(n, 0u);
    AEAD_CHECK(out[0] == 0x5Au);

    /* Zero length is a no-op and does not advance the phase. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_update(&sc, NULL, 0u, NULL, 0u, &n),
                      (uint64_t)AEAD_OK);
    AEAD_CHECK_EQ_U64(n, 0u);
    AEAD_CHECK_EQ_U64((uint64_t)aead_ctx_state(&sc),
                      (uint64_t)AEAD_STATE_READY);
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_mode(&sc),
                      (uint64_t)AEAD_MODE_CTR);
    /* The counter starts at 1, so 2^128 - 1 blocks remain; the helper
     * saturates at UINT64_MAX for that. */
    AEAD_CHECK(aead_ctr_remaining(&sc) > 1000000u);

    /* Partial overlap is rejected. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_update(&sc, buf, 16u, buf + 8,
                                                   sizeof(buf) - 8u, &n),
                      (uint64_t)AEAD_ERR_OVERLAP);
    AEAD_CHECK_EQ_U64(n, 0u);

    /* Exact in-place is fine. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_update(&sc, buf, 16u, buf,
                                                   sizeof(buf), &n),
                      (uint64_t)AEAD_OK);
    AEAD_CHECK_EQ_U64(n, 16u);

    /* final() then any further call is AEAD_ERR_STATE. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_final(&sc, out, sizeof(out), &n),
                      (uint64_t)AEAD_OK);
    AEAD_CHECK_EQ_U64(n, 0u);
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_update(&sc, buf, 16u, out,
                                                   sizeof(out), &n),
                      (uint64_t)AEAD_ERR_STATE);
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_final(&sc, out, sizeof(out), &n),
                      (uint64_t)AEAD_ERR_STATE);
    aead_stream_clear(&sc);

    /* An uninitialised context is rejected, not trusted. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_update(&sc, buf, 16u, out,
                                                   sizeof(out), &n),
                      (uint64_t)AEAD_ERR_STATE);
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_mode(&sc),
                      (uint64_t)AEAD_MODE_NONE);
    AEAD_CHECK_EQ_U64(aead_ctr_remaining(&sc), 0u);
    aead_stream_clear(&sc);
    aead_stream_clear(NULL);

    /* NO_PADDING with a residual block: INCOMPLETE_BLOCK at final(). */
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init_encrypt(&sc, &k, AEAD_MODE_CBC,
                                                         iv, 16u,
                                                         AEAD_FLAG_NO_PADDING),
                      (uint64_t)AEAD_OK);
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_update(&sc, buf, 20u, out,
                                                   sizeof(out), &n),
                      (uint64_t)AEAD_OK);
    AEAD_CHECK_EQ_U64(n, 16u);
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_final(&sc, out, sizeof(out), &n),
                      (uint64_t)AEAD_ERR_INCOMPLETE_BLOCK);
    aead_stream_clear(&sc);

    /* final() with no data at all in a padded decrypt: AUTH_FAILED, not OK. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init_decrypt(&sc, &k, AEAD_MODE_CBC,
                                                         iv, 16u, 0u),
                      (uint64_t)AEAD_OK);
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_final(&sc, out, sizeof(out), &n),
                      (uint64_t)AEAD_ERR_AUTH_FAILED);

    /* A tampered pad wipes both the output buffer and the context. */
    {
        uint8_t ct[64];
        uint8_t pt[64];
        size_t clen = 0u;

        AEAD_CHECK_EQ_U64((uint64_t)aead_mode_oneshot(AEAD_MODE_CBC,
                                                      AEAD_ENCRYPT, &k, iv, 16u,
                                                      buf, 20u, ct, sizeof(ct),
                                                      &clen, AEAD_FLAG_NONE),
                          (uint64_t)AEAD_OK);
        AEAD_CHECK_EQ_U64(clen, 32u);
        ct[31] = (uint8_t)(ct[31] ^ 0x80u);
        memset(pt, 0x77, sizeof(pt));
        st = aead_mode_oneshot(AEAD_MODE_CBC, AEAD_DECRYPT, &k, iv, 16u,
                               ct, clen, pt, sizeof(pt), &n, AEAD_FLAG_NONE);
        AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_ERR_AUTH_FAILED);
        for (i = 0u; i < sizeof(pt); i++) {
            AEAD_CHECK(pt[i] == 0u);
        }
    }

    /* One-shot wrappers: NULL out_len, tiny out_cap, unsupported modes. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_cbc_encrypt(&k, iv, 16u, buf, 16u, out,
                                                 sizeof(out), NULL),
                      (uint64_t)AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64((uint64_t)aead_cbc_encrypt(&k, iv, 16u, buf, 16u, out,
                                                 16u, &n),
                      (uint64_t)AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK_EQ_U64((uint64_t)aead_mode_oneshot(AEAD_MODE_XTS, AEAD_ENCRYPT,
                                                  &k, iv, 16u, buf, 16u, out,
                                                  sizeof(out), &n, 0u),
                      (uint64_t)AEAD_ERR_NOT_SUPPORTED);
    AEAD_CHECK_EQ_U64((uint64_t)aead_mode_oneshot(AEAD_MODE_GCM, AEAD_ENCRYPT,
                                                  &k, iv, 16u, buf, 16u, out,
                                                  sizeof(out), &n, 0u),
                      (uint64_t)AEAD_ERR_NOT_SUPPORTED);

    aead_key_clear(&k);
}

/* ------------------------------------------------------------------ */
/* CTR counter exhaustion                                              */
/* ------------------------------------------------------------------ */

AEAD_TEST(modes_ctr_counter_exhaustion)
{
    uint8_t key[16];
    uint8_t iv[16];
    uint8_t in[64];
    uint8_t out[64];
    aead_key k;
    aead_stream_ctx sc;
    size_t n = 0u;
    size_t i;
    aead_status st;

    for (i = 0u; i < 16u; i++) {
        key[i] = (uint8_t)(0xC0u + i);
        iv[i] = 0u;
    }
    for (i = 0u; i < sizeof(in); i++) {
        in[i] = (uint8_t)(i * 3u);
    }
    AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&k, AEAD_CIPHER_AES_128, key,
                                              16u),
                      (uint64_t)AEAD_OK);

    /*
     * Low-32 mode with the low word at 0xFFFFFFFF: exactly one block of
     * keystream is left before the counter wraps.
     */
    iv[12] = 0xFFu;
    iv[13] = 0xFFu;
    iv[14] = 0xFFu;
    iv[15] = 0xFFu;
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init_encrypt(&sc, &k, AEAD_MODE_CTR,
                                                         iv, 16u,
                                                         AEAD_FLAG_CTR_LOW32),
                      (uint64_t)AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_ctr_remaining(&sc), 16u);

    /* 17 bytes needs two blocks: rejected before any byte is written. */
    memset(out, 0xA5, sizeof(out));
    st = aead_stream_update(&sc, in, 17u, out, sizeof(out), &n);
    AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_ERR_COUNTER_EXHAUSTED);
    AEAD_CHECK_EQ_U64(n, 0u);
    AEAD_CHECK(out[0] == 0xA5u);
    /* The context is in the failed state now. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_update(&sc, in, 1u, out,
                                                   sizeof(out), &n),
                      (uint64_t)AEAD_ERR_STATE);
    aead_stream_clear(&sc);

    /* Exactly 16 bytes is allowed and consumes the whole domain. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init_encrypt(&sc, &k, AEAD_MODE_CTR,
                                                         iv, 16u,
                                                         AEAD_FLAG_CTR_LOW32),
                      (uint64_t)AEAD_OK);
    st = aead_stream_update(&sc, in, 16u, out, sizeof(out), &n);
    AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
    AEAD_CHECK_EQ_U64(n, 16u);
    AEAD_CHECK_EQ_U64(aead_ctr_remaining(&sc), 0u);
    st = aead_stream_update(&sc, in, 1u, out, sizeof(out), &n);
    AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_ERR_COUNTER_EXHAUSTED);
    aead_stream_clear(&sc);

    /* Full 128-bit mode: no wrap with a small message. */
    iv[0] = 0x01u;
    iv[12] = 0u;
    iv[13] = 0u;
    iv[14] = 0u;
    iv[15] = 0u;
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init_encrypt(&sc, &k, AEAD_MODE_CTR,
                                                         iv, 16u, 0u),
                      (uint64_t)AEAD_OK);
    st = aead_stream_update(&sc, in, 48u, out, sizeof(out), &n);
    AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
    AEAD_CHECK_EQ_U64(n, 48u);
    AEAD_CHECK(aead_ctr_remaining(&sc) > 1000000u);
    aead_stream_clear(&sc);

    /* Non-CTR modes report UNLIMITED. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_stream_init_encrypt(&sc, &k, AEAD_MODE_CBC,
                                                         iv, 16u, 0u),
                      (uint64_t)AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_ctr_remaining(&sc),
                      (uint64_t)AEAD_CTR_REMAINING_UNLIMITED);
    aead_stream_clear(&sc);

    aead_key_clear(&k);
}

/* ------------------------------------------------------------------ */
/* CTR_LOW32 vs full-width increment                                   */
/* ------------------------------------------------------------------ */

AEAD_TEST(modes_ctr_low32_flag)
{
    uint8_t key[16];
    uint8_t iv_full[16];
    uint8_t iv_low[16];
    uint8_t msg[64];
    uint8_t full[64];
    uint8_t low[64];
    aead_key k;
    size_t i;
    aead_status st;

    for (i = 0u; i < 16u; i++) {
        key[i] = (uint8_t)(0x10u * (i + 1u));
        msg[i] = (uint8_t)(i + 1u);
    }
    memset(msg + 16, 0x42, sizeof(msg) - 16u);

    /*
     * The flag has two observable effects: the increment touches only the low
     * 32-bit word, and the counter domain is 2^32 blocks instead of 2^128.
     * A carry out of the low word cannot be observed as keystream, because
     * AEAD_FLAG_CTR_LOW32 reports exhaustion on wrap (that is the whole point
     * of the flag), so the observable difference is the domain size and the
     * reported remaining count.
     */
    memset(iv_full, 0, sizeof(iv_full));
    iv_full[11] = 0x11u;  /* byte just above the low 32-bit word */
    iv_full[12] = 0xFFu;
    iv_full[13] = 0xFFu;
    iv_full[14] = 0xFFu;
    iv_full[15] = 0xFEu;  /* exactly two blocks of keystream left */
    memcpy(iv_low, iv_full, 16u);

    AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&k, AEAD_CIPHER_AES_128, key,
                                              16u),
                      (uint64_t)AEAD_OK);

    /* Two blocks: both modes agree byte for byte (the low word has not
     * wrapped yet in either). */
    st = aead_mode_oneshot(AEAD_MODE_CTR, AEAD_ENCRYPT, &k, iv_full, 16u,
                           msg, 32u, full, sizeof(full), &i, AEAD_FLAG_NONE);
    AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
    AEAD_CHECK_EQ_U64(i, 32u);
    st = aead_mode_oneshot(AEAD_MODE_CTR, AEAD_ENCRYPT, &k, iv_low, 16u,
                           msg, 32u, low, sizeof(low), &i,
                           AEAD_FLAG_CTR_LOW32);
    AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
    AEAD_CHECK_EQ_U64(i, 32u);
    AEAD_CHECK_EQ_MEM(full, low, 32u);

    /* One more block: LOW32 is exhausted, full-width is not. */
    st = aead_mode_oneshot(AEAD_MODE_CTR, AEAD_ENCRYPT, &k, iv_low, 16u,
                           msg, 48u, low, sizeof(low), &i,
                           AEAD_FLAG_CTR_LOW32);
    AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_ERR_COUNTER_EXHAUSTED);
    st = aead_mode_oneshot(AEAD_MODE_CTR, AEAD_ENCRYPT, &k, iv_full, 16u,
                           msg, 48u, full, sizeof(full), &i, AEAD_FLAG_NONE);
    AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
    AEAD_CHECK_EQ_U64(i, 48u);

    /* The reported domain size differs by construction. */
    {
        aead_stream_ctx sc;

        st = aead_stream_init_encrypt(&sc, &k, AEAD_MODE_CTR, iv_low, 16u,
                                      AEAD_FLAG_CTR_LOW32);
        AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_ctr_remaining(&sc), 32u);
        aead_stream_clear(&sc);

        st = aead_stream_init_encrypt(&sc, &k, AEAD_MODE_CTR, iv_full, 16u,
                                      AEAD_FLAG_NONE);
        AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
        AEAD_CHECK(aead_ctr_remaining(&sc) > 1000000u);
        aead_stream_clear(&sc);
    }

    /* Low-32 increment must leave the upper 96 bits untouched: start with a
     * non-zero high part, feed exactly the two available blocks, and compare
     * against a hand-computed counter. */
    {
        uint8_t ref_iv[16];
        uint8_t ref[64];
        size_t refn = 0u;

        memcpy(ref_iv, iv_full, 16u);
        ref_iv[12] = 0xFFu;   /* second block counter: low word 0xFFFFFFFF */
        ref_iv[13] = 0xFFu;
        ref_iv[14] = 0xFFu;
        ref_iv[15] = 0xFFu;
        st = aead_mode_oneshot(AEAD_MODE_CTR, AEAD_ENCRYPT, &k, ref_iv, 16u,
                               msg + 16, 16u, ref, sizeof(ref), &refn,
                               AEAD_FLAG_CTR_LOW32);
        AEAD_CHECK_EQ_U64((uint64_t)st, (uint64_t)AEAD_OK);
        AEAD_CHECK_EQ_MEM(low + 16, ref, 16u);
    }

    aead_key_clear(&k);
}
