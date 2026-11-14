/*
 * test_aead_failure_hygiene.c -- what a failed AEAD open must leave behind.
 *
 * Two properties, neither of which any test covered for the six core modes
 * before this file (process T97):
 *
 *   1. PLAINTEXT NON-DISCLOSURE ON FAILURE.  Every AEAD decrypt must zeroise the
 *      whole caller output buffer when authentication fails.  the src/aead sources all
 *      do this (`aead_secure_zero(out, out_cap)` on the AUTH_FAILED path), but
 *      the only test that ever checked the buffer contents afterwards was
 *      tests/aead/test_aead_extra.c, which covers AEGIS/XAES/Ascon -- three
 *      algorithms, none of the six the library is actually built around.  SIV
 *      and GCM-SIV had no zeroisation assertion at all.  A regression here
 *      hands an attacker the unauthenticated plaintext of a forged message, so
 *      it is worth an explicit test rather than a reading of the source.
 *
 *      The check is deliberately strict: the ENTIRE out[0 .. out_cap) range must
 *      be zero, not just the first `in_len` bytes, because a partial wipe leaves
 *      stale plaintext from an earlier operation past the end of this message.
 *
 *   2. MALFORMED INPUT IS REJECTED, NOT TRUSTED.  Each mode has a documented
 *      nonce and tag length domain (GCM nonce 1..2^32-1 and tag 4/8/12..16, CCM
 *      nonce 7..13 and tag 4/6/8/10/12/14/16, OCB nonce <= 15 and tag 8..16,
 *      ...).  A wrong length must be an error, never a silent success and never
 *      a crash -- and the out buffer must not be written on the error path
 *      either.  These are exactly the inputs a fuzzer finds first, so the test
 *      enumerates the boundaries rather than sampling.
 *
 * Copyright waived (CC0-1.0).
 */
#include "runner.h"

#include "aead/aead.h"

#include <stdio.h>
#include <string.h>

#define FH_MLEN   48u
#define FH_ALEN   24u
#define FH_CAP    96u

/* ------------------------------------------------------------------ */
/* Mode table: one row per AEAD construction                           */
/* ------------------------------------------------------------------ */

typedef enum { FH_KEY_AEAD = 0, FH_KEY_SIV = 1 } fh_key_kind;

typedef struct {
    const char *name;
    fh_key_kind key_kind;
    aead_cipher cipher;
    size_t key_bytes;      /* total key material for the mode          */
    size_t nonce_len;      /* a valid nonce length                     */
    size_t tag_len;        /* a valid tag length                       */
    aead_status (*seal)(void *key, const uint8_t *nonce, size_t nonce_len,
                        const uint8_t *aad, size_t aad_len,
                        const uint8_t *in, size_t in_len,
                        uint8_t *out, size_t out_cap,
                        uint8_t *tag, size_t tag_len);
    aead_status (*open)(void *key, const uint8_t *nonce, size_t nonce_len,
                        const uint8_t *aad, size_t aad_len,
                        const uint8_t *in, size_t in_len,
                        uint8_t *out, size_t out_cap,
                        const uint8_t *tag, size_t tag_len);
} fh_mode;

/* Thin adapters so the table can hold one uniform signature. */
static aead_status gcm_seal(void *k, const uint8_t *n, size_t nl,
                            const uint8_t *a, size_t al, const uint8_t *in,
                            size_t il, uint8_t *o, size_t oc, uint8_t *t,
                            size_t tl)
{
    return aead_gcm_seal((const aead_key *)k, n, nl, a, al, in, il, o, oc, t, tl);
}
static aead_status gcm_open(void *k, const uint8_t *n, size_t nl,
                            const uint8_t *a, size_t al, const uint8_t *in,
                            size_t il, uint8_t *o, size_t oc, const uint8_t *t,
                            size_t tl)
{
    return aead_gcm_open((const aead_key *)k, n, nl, a, al, in, il, o, oc, t, tl);
}
static aead_status ccm_seal(void *k, const uint8_t *n, size_t nl,
                            const uint8_t *a, size_t al, const uint8_t *in,
                            size_t il, uint8_t *o, size_t oc, uint8_t *t,
                            size_t tl)
{
    return aead_ccm_seal((const aead_key *)k, n, nl, a, al, in, il, o, oc, t, tl);
}
static aead_status ccm_open(void *k, const uint8_t *n, size_t nl,
                            const uint8_t *a, size_t al, const uint8_t *in,
                            size_t il, uint8_t *o, size_t oc, const uint8_t *t,
                            size_t tl)
{
    return aead_ccm_open((const aead_key *)k, n, nl, a, al, in, il, o, oc, t, tl);
}
static aead_status eax_seal(void *k, const uint8_t *n, size_t nl,
                            const uint8_t *a, size_t al, const uint8_t *in,
                            size_t il, uint8_t *o, size_t oc, uint8_t *t,
                            size_t tl)
{
    return aead_eax_seal((const aead_key *)k, n, nl, a, al, in, il, o, oc, t, tl);
}
static aead_status eax_open(void *k, const uint8_t *n, size_t nl,
                            const uint8_t *a, size_t al, const uint8_t *in,
                            size_t il, uint8_t *o, size_t oc, const uint8_t *t,
                            size_t tl)
{
    return aead_eax_open((const aead_key *)k, n, nl, a, al, in, il, o, oc, t, tl);
}
static aead_status ocb_seal(void *k, const uint8_t *n, size_t nl,
                            const uint8_t *a, size_t al, const uint8_t *in,
                            size_t il, uint8_t *o, size_t oc, uint8_t *t,
                            size_t tl)
{
    return aead_ocb_seal((const aead_key *)k, n, nl, a, al, in, il, o, oc, t, tl);
}
static aead_status ocb_open(void *k, const uint8_t *n, size_t nl,
                            const uint8_t *a, size_t al, const uint8_t *in,
                            size_t il, uint8_t *o, size_t oc, const uint8_t *t,
                            size_t tl)
{
    return aead_ocb_open((const aead_key *)k, n, nl, a, al, in, il, o, oc, t, tl);
}
static aead_status siv_seal(void *k, const uint8_t *n, size_t nl,
                            const uint8_t *a, size_t al, const uint8_t *in,
                            size_t il, uint8_t *o, size_t oc, uint8_t *t,
                            size_t tl)
{
    return aead_siv_seal((const aead_siv_key *)k, n, nl, a, al, in, il, o, oc,
                         t, tl);
}
static aead_status siv_open(void *k, const uint8_t *n, size_t nl,
                            const uint8_t *a, size_t al, const uint8_t *in,
                            size_t il, uint8_t *o, size_t oc, const uint8_t *t,
                            size_t tl)
{
    return aead_siv_open((const aead_siv_key *)k, n, nl, a, al, in, il, o, oc,
                         t, tl);
}
static aead_status gcmsiv_seal(void *k, const uint8_t *n, size_t nl,
                               const uint8_t *a, size_t al, const uint8_t *in,
                               size_t il, uint8_t *o, size_t oc, uint8_t *t,
                               size_t tl)
{
    return aead_gcm_siv_seal((const aead_siv_key *)k, n, nl, a, al, in, il, o,
                             oc, t, tl);
}
static aead_status gcmsiv_open(void *k, const uint8_t *n, size_t nl,
                               const uint8_t *a, size_t al, const uint8_t *in,
                               size_t il, uint8_t *o, size_t oc, const uint8_t *t,
                               size_t tl)
{
    return aead_gcm_siv_open((const aead_siv_key *)k, n, nl, a, al, in, il, o,
                             oc, t, tl);
}

/*
 * SM4 has its own AEAD entry points (aead_sm4_gcm_* / aead_sm4_ccm_*), so the
 * SM4 rows use dedicated adapters.  Pointing them at the AES entry points --
 * which an earlier draft did -- would have silently tested AES twice and left
 * SM4-GCM/SM4-CCM's failure paths uncovered while the suite still looked green.
 */
static aead_status sm4gcm_seal(void *k, const uint8_t *n, size_t nl,
                               const uint8_t *a, size_t al, const uint8_t *in,
                               size_t il, uint8_t *o, size_t oc, uint8_t *t,
                               size_t tl)
{
    return aead_sm4_gcm_seal((const aead_key *)k, n, nl, a, al, in, il, o, oc,
                             t, tl);
}
static aead_status sm4gcm_open(void *k, const uint8_t *n, size_t nl,
                               const uint8_t *a, size_t al, const uint8_t *in,
                               size_t il, uint8_t *o, size_t oc, const uint8_t *t,
                               size_t tl)
{
    return aead_sm4_gcm_open((const aead_key *)k, n, nl, a, al, in, il, o, oc,
                             t, tl);
}
static aead_status sm4ccm_seal(void *k, const uint8_t *n, size_t nl,
                               const uint8_t *a, size_t al, const uint8_t *in,
                               size_t il, uint8_t *o, size_t oc, uint8_t *t,
                               size_t tl)
{
    return aead_sm4_ccm_seal((const aead_key *)k, n, nl, a, al, in, il, o, oc,
                             t, tl);
}
static aead_status sm4ccm_open(void *k, const uint8_t *n, size_t nl,
                               const uint8_t *a, size_t al, const uint8_t *in,
                               size_t il, uint8_t *o, size_t oc, const uint8_t *t,
                               size_t tl)
{
    return aead_sm4_ccm_open((const aead_key *)k, n, nl, a, al, in, il, o, oc,
                             t, tl);
}

static const fh_mode kModes[] = {
    { "aes-gcm",     FH_KEY_AEAD, AEAD_CIPHER_AES_128, 16u, 12u, 16u,
      gcm_seal, gcm_open },
    { "aes-ccm",     FH_KEY_AEAD, AEAD_CIPHER_AES_128, 16u, 12u, 16u,
      ccm_seal, ccm_open },
    { "aes-eax",     FH_KEY_AEAD, AEAD_CIPHER_AES_128, 16u, 12u, 16u,
      eax_seal, eax_open },
    { "aes-ocb",     FH_KEY_AEAD, AEAD_CIPHER_AES_128, 16u, 12u, 16u,
      ocb_seal, ocb_open },
    { "aes-siv",     FH_KEY_SIV,  AEAD_CIPHER_AES_128, 32u, 12u, 16u,
      siv_seal, siv_open },
    { "aes-gcm-siv", FH_KEY_SIV,  AEAD_CIPHER_AES_128, 32u, 12u, 16u,
      gcmsiv_seal, gcmsiv_open },
    { "sm4-gcm",     FH_KEY_AEAD, AEAD_CIPHER_SM4,     16u, 12u, 16u,
      sm4gcm_seal, sm4gcm_open },
    { "sm4-ccm",     FH_KEY_AEAD, AEAD_CIPHER_SM4,     16u, 12u, 16u,
      sm4ccm_seal, sm4ccm_open }
};

#define FH_MODE_COUNT (sizeof(kModes) / sizeof(kModes[0]))

/* ------------------------------------------------------------------ */
/* Shared buffers                                                      */
/* ------------------------------------------------------------------ */

static uint8_t g_key[32];
static uint8_t g_nonce[16];
static uint8_t g_aad[FH_ALEN];
static uint8_t g_pt[FH_MLEN];
static uint8_t g_ct[FH_CAP];
static uint8_t g_tag[16];
static uint8_t g_out[FH_CAP];

static void fill(uint8_t *p, size_t n, uint8_t seed)
{
    size_t i;

    for (i = 0; i < n; i++) {
        p[i] = (uint8_t)(seed + i * 7u);
    }
}

static int all_zero(const uint8_t *p, size_t n)
{
    size_t i;

    for (i = 0; i < n; i++) {
        if (p[i] != 0u) {
            return 0;
        }
    }
    return 1;
}

/* Build a working key for `m` into `key`.  Returns AEAD_OK on success. */
static aead_status make_key(const fh_mode *m, void *key)
{
    if (m->key_kind == FH_KEY_SIV) {
        return aead_siv_key_init((aead_siv_key *)key, m->cipher, g_key,
                                 m->key_bytes);
    }
    return aead_key_init((aead_key *)key, m->cipher, g_key, m->key_bytes);
}

/* ------------------------------------------------------------------ */
/* Case 1: a failed open must zeroise the whole output buffer          */
/* ------------------------------------------------------------------ */

AEAD_TEST(failed_open_zeroises_output)
{
    aead_key key_store;
    aead_siv_key siv_store;
    size_t mi;

    fill(g_key, sizeof(g_key), 0x11);
    fill(g_nonce, sizeof(g_nonce), 0x22);
    fill(g_aad, sizeof(g_aad), 0x33);
    fill(g_pt, sizeof(g_pt), 0x44);

    for (mi = 0; mi < FH_MODE_COUNT; mi++) {
        const fh_mode *m = &kModes[mi];
        void *key = (m->key_kind == FH_KEY_SIV) ? (void *)&siv_store
                                                : (void *)&key_store;
        aead_status st;

        memset(&key_store, 0, sizeof(key_store));
        memset(&siv_store, 0, sizeof(siv_store));

        st = make_key(m, key);
        AEAD_CHECK_MSG(st == AEAD_OK, m->name);
        if (st != AEAD_OK) {
            continue;
        }

        memset(g_tag, 0, sizeof(g_tag));
        st = m->seal(key, g_nonce, m->nonce_len, g_aad, sizeof(g_aad), g_pt,
                     sizeof(g_pt), g_ct, sizeof(g_ct), g_tag, m->tag_len);
        AEAD_CHECK_MSG(st == AEAD_OK, m->name);
        if (st != AEAD_OK) {
            continue;
        }

        /* Baseline: the untampered message opens and reproduces the plaintext. */
        memset(g_out, 0, sizeof(g_out));
        st = m->open(key, g_nonce, m->nonce_len, g_aad, sizeof(g_aad), g_ct,
                     sizeof(g_pt), g_out, sizeof(g_out), g_tag, m->tag_len);
        AEAD_CHECK_MSG(st == AEAD_OK, m->name);
        AEAD_CHECK_EQ_MEM(g_out, g_pt, sizeof(g_pt));

        /* Tamper the ciphertext.  Pre-fill the output with a recognisable
         * pattern so "zero" cannot be confused with "never written". */
        g_ct[FH_MLEN / 2u] ^= 0x01u;
        memset(g_out, 0xA5, sizeof(g_out));
        st = m->open(key, g_nonce, m->nonce_len, g_aad, sizeof(g_aad), g_ct,
                     sizeof(g_pt), g_out, sizeof(g_out), g_tag, m->tag_len);
        AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED, m->name);
        /* The WHOLE capacity, not just in_len: stale plaintext past the end of
         * this message is still a disclosure. */
        AEAD_CHECK_MSG(all_zero(g_out, sizeof(g_out)), m->name);
        g_ct[FH_MLEN / 2u] ^= 0x01u;

        /* Tamper the tag. */
        g_tag[0] ^= 0x80u;
        memset(g_out, 0xA5, sizeof(g_out));
        st = m->open(key, g_nonce, m->nonce_len, g_aad, sizeof(g_aad), g_ct,
                     sizeof(g_pt), g_out, sizeof(g_out), g_tag, m->tag_len);
        AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED, m->name);
        AEAD_CHECK_MSG(all_zero(g_out, sizeof(g_out)), m->name);
        g_tag[0] ^= 0x80u;

        /* Tamper the AAD. */
        g_aad[0] ^= 0x01u;
        memset(g_out, 0xA5, sizeof(g_out));
        st = m->open(key, g_nonce, m->nonce_len, g_aad, sizeof(g_aad), g_ct,
                     sizeof(g_pt), g_out, sizeof(g_out), g_tag, m->tag_len);
        AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED, m->name);
        AEAD_CHECK_MSG(all_zero(g_out, sizeof(g_out)), m->name);
        g_aad[0] ^= 0x01u;

        /* Tamper the nonce. */
        g_nonce[0] ^= 0x01u;
        memset(g_out, 0xA5, sizeof(g_out));
        st = m->open(key, g_nonce, m->nonce_len, g_aad, sizeof(g_aad), g_ct,
                     sizeof(g_pt), g_out, sizeof(g_out), g_tag, m->tag_len);
        AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED, m->name);
        AEAD_CHECK_MSG(all_zero(g_out, sizeof(g_out)), m->name);
        g_nonce[0] ^= 0x01u;

        /* A NULL key must be rejected without writing anything.  Note the
         * assertion is "unchanged", NOT "zeroed": an argument-validation
         * failure happens before the function owns the output buffer, so it must
         * not touch it.  Zeroising here would also be defensible, but it would
         * hide a real bug -- a function that writes the buffer and only then
         * notices the NULL key. */
        memset(g_out, 0xA5, sizeof(g_out));
        st = m->open(NULL, g_nonce, m->nonce_len, g_aad, sizeof(g_aad), g_ct,
                     sizeof(g_pt), g_out, sizeof(g_out), g_tag, m->tag_len);
        AEAD_CHECK_MSG(st == AEAD_ERR_NULL_PTR, m->name);
        AEAD_CHECK_MSG(g_out[0] == 0xA5u && g_out[FH_CAP - 1u] == 0xA5u,
                       m->name);
    }
}

/* ------------------------------------------------------------------ */
/* Case 2: malformed lengths are rejected, and nothing is written      */
/* ------------------------------------------------------------------ */

/*
 * Every mode documents a nonce and tag length domain.  These are the inputs a
 * fuzzer reaches first, so the boundaries are enumerated rather than sampled:
 * for each mode, a set of nonce lengths and tag lengths that the header says
 * are invalid must all be refused with a length error, must not be accepted as
 * success, and must leave the output buffer untouched.
 *
 * "Leave the output untouched" is checked separately from "returns an error":
 * a function that writes the buffer and THEN returns an error has still handed
 * back unauthenticated plaintext.
 */
typedef struct {
    const char *name;
    /* The mode's OWN entry points.  An earlier draft hard-coded
     * aead_gcm_seal/aead_gcm_open for every row, so the "CCM" and "OCB" rows
     * were silently testing GCM's length policy and failing on GCM's answers.
     * Carrying the function pointers is the only way this table can mean what
     * its name says. */
    aead_status (*seal)(void *key, const uint8_t *nonce, size_t nonce_len,
                        const uint8_t *aad, size_t aad_len,
                        const uint8_t *in, size_t in_len,
                        uint8_t *out, size_t out_cap,
                        uint8_t *tag, size_t tag_len);
    aead_status (*open)(void *key, const uint8_t *nonce, size_t nonce_len,
                        const uint8_t *aad, size_t aad_len,
                        const uint8_t *in, size_t in_len,
                        uint8_t *out, size_t out_cap,
                        const uint8_t *tag, size_t tag_len);
    size_t bad_nonce[8];   /* terminated by FH_END; the array must be
                            * wider than the longest list, or the sentinel
                            * is silently dropped and the loop reads past
                            * the end (which is exactly what happened) */
    size_t bad_tag[8];
} fh_bounds;

#define FH_END ((size_t)-1)

/*
 * Boundaries read from each mode's own validation code, not from memory:
 *   aead_gcm.c:189   nonce_len == 0 || > 2^32-1  -> AEAD_ERR_NONCE_LEN
 *   aead_gcm.c:32    tag in {4, 8, 12..16}; 5, 6, 7, 9, 10, 11 are NOT admitted
 *                    (SP 800-38D 5.2.1.2; no conforming peer accepts them)
 *   aead_ccm.c:162   nonce < 7 || > 13
 *   aead_eax.c:103   nonce_len == 0 || > 2^32-1
 *   aead_ocb.c:224   nonce == 0 || > AEAD_OCB_MAX_NONCE_BYTES (15)
 *
 * An earlier draft listed nonce length 2 as invalid for GCM.  It is VALID:
 * GCM admits any non-zero nonce length, deriving J0 by GHASH for the lengths
 * other than 12.  The test was wrong, not the library -- which is exactly why
 * the boundaries are enumerated from the source instead of assumed.
 */
static const fh_bounds kBounds[] = {
    /* Every list below MUST end with an explicit FH_END.  The first draft's
     * GCM tag list was exactly six entries long and had no terminator, so the
     * loop ran past the array into stack garbage and reported tag_len values
     * like 94919500637213.  A sentinel-terminated list is only safe if the
     * sentinel is actually written. */
    /* GCM: any non-zero nonce; tag 4, 8, 12..16 only. */
    { "aes-gcm", gcm_seal, gcm_open,
      { 0u, FH_END }, { 0u, 1u, 2u, 3u, 5u, 17u, FH_END } },
    /* CCM: nonce 7..13; tag 4/6/8/10/12/14/16. */
    { "aes-ccm", ccm_seal, ccm_open,
      { 0u, 6u, 14u, FH_END }, { 0u, 5u, 7u, 9u, 11u, 17u, FH_END } },
    /* EAX: any non-zero nonce. */
    { "aes-eax", eax_seal, eax_open,
      { 0u, FH_END }, { 0u, 17u, FH_END } },
    /* OCB: nonce 1..15; tag 8..16. */
    { "aes-ocb", ocb_seal, ocb_open,
      { 0u, 16u, 17u, FH_END }, { 0u, 7u, 17u, FH_END } }
};

#define FH_BOUNDS_COUNT (sizeof(kBounds) / sizeof(kBounds[0]))

AEAD_TEST(malformed_lengths_rejected_without_writing)
{
    aead_key key_store;
    size_t bi;
    size_t i;

    fill(g_key, sizeof(g_key), 0x55);
    fill(g_nonce, sizeof(g_nonce), 0x66);
    fill(g_aad, sizeof(g_aad), 0x77);
    fill(g_pt, sizeof(g_pt), 0x88);

    for (bi = 0; bi < FH_BOUNDS_COUNT; bi++) {
        const fh_bounds *b = &kBounds[bi];
        aead_status st;

        memset(&key_store, 0, sizeof(key_store));
        st = aead_key_init(&key_store, AEAD_CIPHER_AES_128, g_key, 16u);
        AEAD_CHECK_MSG(st == AEAD_OK, b->name);
        if (st != AEAD_OK) {
            continue;
        }

        memset(g_tag, 0, sizeof(g_tag));
        st = b->seal(&key_store, g_nonce, 12u, g_aad, sizeof(g_aad), g_pt,
                     sizeof(g_pt), g_ct, sizeof(g_ct), g_tag, 16u);
        AEAD_CHECK_MSG(st == AEAD_OK, b->name);
        if (st != AEAD_OK) {
            continue;
        }

        /* Invalid nonce lengths: must be a length error, buffer untouched. */
        for (i = 0; b->bad_nonce[i] != FH_END; i++) {
            memset(g_out, 0xA5, sizeof(g_out));
            st = b->open(&key_store, g_nonce, b->bad_nonce[i], g_aad,
                         sizeof(g_aad), g_ct, sizeof(g_pt), g_out,
                         sizeof(g_out), g_tag, 16u);
            AEAD_CHECK_MSG(st == AEAD_ERR_NONCE_LEN, b->name);
            AEAD_CHECK_MSG(g_out[0] == 0xA5u && g_out[FH_CAP - 1u] == 0xA5u,
                           b->name);
        }

        /* Invalid tag lengths. */
        for (i = 0; b->bad_tag[i] != FH_END; i++) {
            memset(g_out, 0xA5, sizeof(g_out));
            st = b->open(&key_store, g_nonce, 12u, g_aad, sizeof(g_aad),
                         g_ct, sizeof(g_pt), g_out, sizeof(g_out), g_tag,
                         b->bad_tag[i]);
            AEAD_CHECK_MSG(st == AEAD_ERR_TAG_LEN, b->name);
            AEAD_CHECK_MSG(g_out[0] == 0xA5u && g_out[FH_CAP - 1u] == 0xA5u,
                           b->name);
        }
    }
}

/* ------------------------------------------------------------------ */
/* Case 3: the error code must not depend on the caller's layout       */
/* ------------------------------------------------------------------ */

/*
 * discover D-2026-10-23-164.  `aead_oneshot_validate()` runs BEFORE the mode's
 * own validation and forms the range [tag, tag + tag_len) to test for overlap
 * with the output.  With an unvalidated tag_len that range can reach past the
 * caller's tag buffer and collide with `out`, so the OVERLAP check fired and
 * the caller got AEAD_ERR_OVERLAP instead of AEAD_ERR_TAG_LEN.
 *
 * It was found by building the same test with MSVC: gcc happened to place `out`
 * where the over-long range did not reach it, so gcc returned -10 and MSVC
 * returned -5 for identical inputs.  A caller-visible error code that depends on
 * where the caller put its buffers is a real defect, not a test artefact.
 *
 * This case pins it down directly: the SAME call is made twice with the two
 * layouts that disagreed (out adjacent to tag, and out far from tag) and both
 * must return the same code.  The fix rejects tag_len > AEAD_MAX_TAG_BYTES
 * before any pointer arithmetic.
 */
static uint8_t g_adj_out[96];
static uint8_t g_adj_tag[16];
static uint8_t g_far_tag[16];
static uint8_t g_far_pad[256];   /* separator: keeps g_far_out away from g_far_tag */
static uint8_t g_far_out[96];

AEAD_TEST(error_code_is_layout_independent)
{
    aead_key k;
    aead_status st_adj;
    aead_status st_far;
    static const size_t bad[] = { 17u, 32u, 255u, 1024u };
    size_t i;

    fill(g_key, sizeof(g_key), 0x99);
    fill(g_nonce, sizeof(g_nonce), 0xaa);
    fill(g_aad, sizeof(g_aad), 0xbb);
    fill(g_pt, sizeof(g_pt), 0xcc);

    AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&k, AEAD_CIPHER_AES_128, g_key, 16u),
                      (uint64_t)AEAD_OK);
    memset(g_adj_tag, 0, sizeof(g_adj_tag));
    AEAD_CHECK_EQ_U64((uint64_t)aead_gcm_seal(&k, g_nonce, 12u, g_aad,
                                              sizeof(g_aad), g_pt, sizeof(g_pt),
                                              g_ct, sizeof(g_ct), g_adj_tag, 16u),
                      (uint64_t)AEAD_OK);
    memcpy(g_far_tag, g_adj_tag, sizeof(g_adj_tag));
    /* Touch the separator so the compiler keeps it between the
     * two buffers instead of merging them. */
    memset(g_far_pad, 0, sizeof(g_far_pad));

    for (i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        memset(g_adj_out, 0x5A, sizeof(g_adj_out));
        st_adj = aead_gcm_open(&k, g_nonce, 12u, g_aad, sizeof(g_aad), g_ct,
                               sizeof(g_pt), g_adj_out, sizeof(g_adj_out),
                               g_adj_tag, bad[i]);

        memset(g_far_out, 0x5A, sizeof(g_far_out));
        st_far = aead_gcm_open(&k, g_nonce, 12u, g_aad, sizeof(g_aad), g_ct,
                               sizeof(g_pt), g_far_out, sizeof(g_far_out),
                               g_far_tag, bad[i]);

        AEAD_CHECK_EQ_U64((uint64_t)st_adj, (uint64_t)AEAD_ERR_TAG_LEN);
        AEAD_CHECK_EQ_U64((uint64_t)st_far, (uint64_t)AEAD_ERR_TAG_LEN);
        AEAD_CHECK_EQ_U64((uint64_t)st_adj, (uint64_t)st_far);
    }

    aead_key_clear(&k);
}
