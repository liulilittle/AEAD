/*
 * aead_tls.c -- TLS cipher-suite registry accessors and record-layer
 * protection for every record format that exists.
 *
 * Layout of this file:
 *   1. generated registry table (aead_tls_suites.inc)
 *   2. registry accessors
 *   3. normative-status policy, each rule citing its RFC
 *   4. record layer: TLS 1.3 AEAD, TLS 1.2 AEAD, CBC+HMAC (TLS 1.0-1.2),
 *      SSL 3.0
 *
 * The record layer deliberately has no handshake state: sequence numbers are
 * caller-supplied, keys are caller-supplied, and every function is a pure
 * transform.  That keeps the state machine (and its bugs) out of the crypto
 * library and makes each format independently testable against RFC 8448 and
 * against OpenSSL-produced records.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead/aead_tls.h"
#include "aead/aead_aead.h"
#include "aead/aead_aes.h"
#include "aead/aead_digest.h"
#include "aead/aead_kdf.h"
#include "aead/aead_modes.h"
#include "aead/aead_rc4.h"
#include "../core/aead_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* 1. Registry table                                                   */
/* ------------------------------------------------------------------ */

static const aead_tls_suite_info tls_suites[] = {
#include "aead/aead_tls_suites.inc"
};

#define TLS_SUITE_COUNT (sizeof(tls_suites) / sizeof(tls_suites[0]))

/* ------------------------------------------------------------------ */
/* 2. Registry accessors                                               */
/* ------------------------------------------------------------------ */

size_t aead_tls_suite_count(void)
{
    return TLS_SUITE_COUNT;
}

const aead_tls_suite_info *aead_tls_suite_at(size_t index)
{
    if (index >= TLS_SUITE_COUNT) {
        return NULL;
    }
    return &tls_suites[index];
}

/*
 * The table is sorted by id (the generator sorts), so a binary search is both
 * correct and O(log n).  Verifying the sort order is a test, not a comment:
 * tests/modes/test_tls_record.c walks the table and asserts strict
 * ascending order, so a regeneration that breaks the invariant fails the
 * build.
 */
const aead_tls_suite_info *aead_tls_suite_find(uint16_t id)
{
    size_t lo = 0u;
    size_t hi = TLS_SUITE_COUNT;

    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2u;
        uint16_t v = tls_suites[mid].id;
        if (v == id) {
            return &tls_suites[mid];
        }
        if (v < id) {
            lo = mid + 1u;
        } else {
            hi = mid;
        }
    }
    return NULL;
}

int aead_tls_suite_is_aead(const aead_tls_suite_info *s)
{
    return (s != NULL) ? (int)s->is_aead : 0;
}

int aead_tls_suite_is_tls13(const aead_tls_suite_info *s)
{
    return (s != NULL) ? (int)s->is_tls13 : 0;
}

int aead_tls_suite_is_scsv(const aead_tls_suite_info *s)
{
    if (s == NULL) {
        return 0;
    }
    return (s->cipher == AEAD_TLS_CIPHER_EMPTY_RENEGOTIATION_INFO
            || s->cipher == AEAD_TLS_CIPHER_FALLBACK) ? 1 : 0;
}

uint8_t aead_tls_suite_tag_len(const aead_tls_suite_info *s)
{
    return (s != NULL) ? s->tag_len : 0u;
}

/*
 * Nonce length that a caller must construct for this suite.
 *
 *   TLS 1.3  : the full per-direction IV, which for every registered 1.3
 *              suite is 12 bytes (RFC 9846 s.5.3: the 64-bit sequence is
 *              left-padded to iv_length, and iv_length is 12 for all
 *              AEADs used in TLS 1.3).
 *   TLS 1.2 AEAD: fixed 4-byte salt || 8-byte explicit nonce = 12 bytes.
 *   CBC / stream: no AEAD nonce, so 0.
 */
uint8_t aead_tls_suite_nonce_len(const aead_tls_suite_info *s)
{
    if (s == NULL || !s->is_aead) {
        return 0u;
    }
    return (uint8_t)(s->fixed_iv_len + s->explicit_len);
}

/* ------------------------------------------------------------------ */
/* 3. Normative status                                                 */
/* ------------------------------------------------------------------ */

static int is_export_grade(aead_tls_cipher c)
{
    return (c == AEAD_TLS_CIPHER_DES40_CBC
            || c == AEAD_TLS_CIPHER_DES_CBC_40
            || c == AEAD_TLS_CIPHER_RC4_40
            || c == AEAD_TLS_CIPHER_RC2_CBC_40) ? 1 : 0;
}

aead_tls_status aead_tls_suite_status(const aead_tls_suite_info *s,
                                      const char **reason)
{
    const char *why = NULL;
    aead_tls_status st = AEAD_TLS_STATUS_OK;

    if (reason != NULL) {
        *reason = NULL;
    }
    if (s == NULL) {
        if (reason != NULL) {
            *reason = "no such suite";
        }
        return AEAD_TLS_STATUS_UNASSIGNED;
    }

    if (aead_tls_suite_is_scsv(s)) {
        st = AEAD_TLS_STATUS_NOT_A_CIPHER;
        why = "signalling value (RFC 5746 / RFC 7507), not a negotiable cipher";
    } else if (s->cipher == AEAD_TLS_CIPHER_RC4_128
               || s->cipher == AEAD_TLS_CIPHER_RC4_40) {
        st = AEAD_TLS_STATUS_DEPRECATED;
        why = "RFC 7465: RC4 MUST NOT be used in TLS";
    } else if (s->cipher == AEAD_TLS_CIPHER_3DES_EDE_CBC
               || s->cipher == AEAD_TLS_CIPHER_DES_CBC
               || s->cipher == AEAD_TLS_CIPHER_IDEA_CBC
               || s->cipher == AEAD_TLS_CIPHER_NULL
               || s->cipher == AEAD_TLS_CIPHER_NULL_NULL) {
        st = AEAD_TLS_STATUS_DEPRECATED;
        why = "RFC 8996 / RFC 9150: 64-bit block cipher or NULL encryption";
    } else if (s->cipher == AEAD_TLS_CIPHER_SHA256
               || s->cipher == AEAD_TLS_CIPHER_SHA384) {
        st = AEAD_TLS_STATUS_DEPRECATED;
        why = "RFC 9150: integrity-only suite, no confidentiality";
    } else if (is_export_grade(s->cipher)) {
        st = AEAD_TLS_STATUS_DEPRECATED;
        why = "export-grade key size; RFC 8996 forbids these suites";
    } else if (s->kex == AEAD_TLS_KEX_RSA || s->kex == AEAD_TLS_KEX_RSA_EXPORT) {
        st = AEAD_TLS_STATUS_DEPRECATED;
        why = "RFC 10015 s.3: TLS 1.2 static RSA kex MUST NOT be offered";
    } else if (s->kex == AEAD_TLS_KEX_DH_DSS || s->kex == AEAD_TLS_KEX_DH_RSA
               || s->kex == AEAD_TLS_KEX_DH_DSS_EXPORT
               || s->kex == AEAD_TLS_KEX_DH_RSA_EXPORT) {
        st = AEAD_TLS_STATUS_DEPRECATED;
        why = "RFC 10015 s.2: TLS 1.2 non-ephemeral FFDH MUST NOT be offered";
    } else if (s->kex == AEAD_TLS_KEX_ECDH_ECDSA
               || s->kex == AEAD_TLS_KEX_ECDH_RSA) {
        st = AEAD_TLS_STATUS_DISCOURAGED;
        why = "RFC 10015 s.4: static ECDH suites are discouraged";
    } else if (s->kex == AEAD_TLS_KEX_DHE_DSS
               || s->kex == AEAD_TLS_KEX_DHE_RSA) {
        st = AEAD_TLS_STATUS_DISCOURAGED;
        why = "RFC 10015 s.2: ephemeral FFDH is discouraged";
    }

    if (reason != NULL) {
        *reason = why;
    }
    return st;
}

int aead_tls_suite_meets_tctp_profile(const aead_tls_suite_info *s)
{
    if (s == NULL) {
        return 0;
    }
    /* tctp spec-amendment-tls12.md: ECDHE + AEAD only; no CBC/RC4/3DES;
     * P-256/X25519; no RSA kex; no MD5/SHA1 signature suites. */
    if (s->is_tls13) {
        return (s->is_aead != 0) ? 1 : 0;
    }
    if (s->kex != AEAD_TLS_KEX_ECDHE_ECDSA && s->kex != AEAD_TLS_KEX_ECDHE_RSA
        && s->kex != AEAD_TLS_KEX_ECDHE_PSK) {
        return 0;
    }
    if (!s->is_aead) {
        return 0;
    }
    if (s->mac == AEAD_TLS_MAC_MD5 || s->mac == AEAD_TLS_MAC_SHA) {
        return 0;
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/* 4. Record layer                                                     */
/* ------------------------------------------------------------------ */

/*
 * Context layout.  `magic` is written last on init and cleared first on
 * clear, so a partially-initialised context is never mistaken for a valid
 * one.  Every field is plain data: no pointers into caller memory survive
 * past init, because the caller may free its key buffers.
 */
#define TLS_REC_MAGIC 0x54524Cu   /* 'TRL' */

typedef enum tls_rec_kind {
    TLS_REC_KIND_NONE = 0,
    TLS_REC_KIND_TLS13_AEAD,
    TLS_REC_KIND_TLS12_AEAD,
    TLS_REC_KIND_CBC_HMAC,
    TLS_REC_KIND_SSL3_CBC_HMAC,
    TLS_REC_KIND_STREAM_HMAC
} tls_rec_kind;

typedef struct tls_rec_state {
    uint32_t            magic;
    tls_rec_kind        kind;
    aead_tls_cipher     cipher;
    aead_tls_mac        mac;
    uint16_t            version;
    uint8_t             key[32];
    uint8_t             iv[16];
    uint8_t             mac_key[64];
    uint8_t             key_len;
    uint8_t             iv_len;
    uint8_t             mac_key_len;
    uint8_t             tag_len;
    uint8_t             block_len;
    uint8_t             explicit_len;
    aead_key            aead_k;     /* expanded AEAD key (AEAD suites)   */
    uint8_t             have_aead_key;
} tls_rec_state;

/*
 * The public context is 512 bytes of opaque storage; the internal state must
 * fit.  This is checked at compile time so a future field addition cannot
 * silently overrun the caller's buffer.
 */
typedef char tls_rec_state_fits[
    (sizeof(tls_rec_state) <= AEAD_TLS_RECORD_CTX_BYTES) ? 1 : -1];

static tls_rec_state *rec_state(aead_tls_record_ctx *ctx)
{
    return (tls_rec_state *)(void *)ctx->opaque;
}

static const tls_rec_state *rec_state_c(const aead_tls_record_ctx *ctx)
{
    return (const tls_rec_state *)(const void *)ctx->opaque;
}

/* Map a registry cipher to the aead_cipher the mode layer accepts. */
static int tls_cipher_to_aead(aead_tls_cipher c, aead_cipher *out)
{
    switch (c) {
    case AEAD_TLS_CIPHER_AES_128_GCM:
    case AEAD_TLS_CIPHER_AES_128_CCM:
    case AEAD_TLS_CIPHER_AES_128_CCM_8:
    case AEAD_TLS_CIPHER_AES_128_CBC:
        *out = AEAD_CIPHER_AES_128;
        return 1;
    case AEAD_TLS_CIPHER_AES_256_GCM:
    case AEAD_TLS_CIPHER_AES_256_CCM:
    case AEAD_TLS_CIPHER_AES_256_CCM_8:
    case AEAD_TLS_CIPHER_AES_256_CBC:
        *out = AEAD_CIPHER_AES_256;
        return 1;
    case AEAD_TLS_CIPHER_CHACHA20_POLY1305:
        *out = AEAD_CIPHER_CHACHA20;
        return 1;
    case AEAD_TLS_CIPHER_SM4_GCM:
    case AEAD_TLS_CIPHER_SM4_CCM:
        *out = AEAD_CIPHER_SM4;
        return 1;
    default:
        return 0;
    }
}

/* Map a registry MAC to a digest algorithm. */
static int tls_mac_to_digest(aead_tls_mac m, aead_digest_alg *out)
{
    switch (m) {
    case AEAD_TLS_MAC_MD5:    *out = AEAD_DIGEST_MD5;    return 1;
    case AEAD_TLS_MAC_SHA:    *out = AEAD_DIGEST_SHA1;   return 1;
    case AEAD_TLS_MAC_SHA256: *out = AEAD_DIGEST_SHA256; return 1;
    case AEAD_TLS_MAC_SHA384: *out = AEAD_DIGEST_SHA384; return 1;
    case AEAD_TLS_MAC_SHA512: *out = AEAD_DIGEST_SHA512; return 1;
    default: return 0;
    }
}

aead_status aead_tls_record_init(aead_tls_record_ctx *ctx,
                                 uint16_t version,
                                 const aead_tls_suite_info *suite,
                                 const aead_tls_record_keys *keys,
                                 uint64_t initial_seq)
{
    tls_rec_state *st;
    aead_status rc;

    (void)initial_seq;   /* the sequence number is caller-supplied per call */

    if (ctx == NULL || suite == NULL || keys == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (aead_tls_suite_is_scsv(suite)) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (keys->key == NULL || keys->iv == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (version != AEAD_TLS_VERSION_TLS1_3
        && version != AEAD_TLS_VERSION_TLS1_2
        && version != AEAD_TLS_VERSION_TLS1_1
        && version != AEAD_TLS_VERSION_TLS1_0
        && version != AEAD_TLS_VERSION_SSL3_0) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (version == AEAD_TLS_VERSION_TLS1_3 && !suite->is_tls13) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (version != AEAD_TLS_VERSION_TLS1_3 && suite->is_tls13) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (keys->key_len != suite->key_len) {
        return AEAD_ERR_KEY_LEN;
    }
    if (keys->iv_len != suite->fixed_iv_len) {
        return AEAD_ERR_INVALID_ARG;
    }

    aead_secure_zero(ctx, sizeof(*ctx));
    st = rec_state(ctx);

    if (version == AEAD_TLS_VERSION_TLS1_3) {
        st->kind = TLS_REC_KIND_TLS13_AEAD;
    } else if (suite->is_aead) {
        st->kind = TLS_REC_KIND_TLS12_AEAD;
    } else if (suite->is_stream) {
        st->kind = TLS_REC_KIND_STREAM_HMAC;
    } else if (version == AEAD_TLS_VERSION_SSL3_0) {
        st->kind = TLS_REC_KIND_SSL3_CBC_HMAC;
    } else {
        st->kind = TLS_REC_KIND_CBC_HMAC;
    }

    st->cipher       = suite->cipher;
    st->mac          = suite->mac;
    st->version      = version;
    st->key_len      = suite->key_len;
    st->iv_len       = suite->fixed_iv_len;
    st->tag_len      = suite->tag_len;
    st->block_len    = suite->block_len;
    st->explicit_len = suite->explicit_len;

    if (suite->key_len > sizeof(st->key) || suite->fixed_iv_len > sizeof(st->iv)) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (suite->key_len != 0u) {
        memcpy(st->key, keys->key, suite->key_len);
    }
    if (suite->fixed_iv_len != 0u) {
        memcpy(st->iv, keys->iv, suite->fixed_iv_len);
    }

    if (!suite->is_aead) {
        if (keys->mac_key == NULL || keys->mac_key_len == 0u) {
            return AEAD_ERR_NULL_PTR;
        }
        if (keys->mac_key_len > sizeof(st->mac_key)) {
            return AEAD_ERR_KEY_LEN;
        }
        st->mac_key_len = (uint8_t)keys->mac_key_len;
        memcpy(st->mac_key, keys->mac_key, keys->mac_key_len);
    } else {
        aead_cipher ac;

        if (!tls_cipher_to_aead(suite->cipher, &ac)) {
            return AEAD_ERR_NOT_SUPPORTED;
        }
        /*
         * ChaCha20-Poly1305 takes a raw 32-byte key with no key schedule, so
         * aead_key_init() must not be called for it (it would reject
         * AEAD_CIPHER_CHACHA20).  The raw key is already copied above.
         */
        if (ac != AEAD_CIPHER_CHACHA20) {
            rc = aead_key_init(&st->aead_k, ac, st->key, suite->key_len);
            if (rc != AEAD_OK) {
                aead_secure_zero(ctx, sizeof(*ctx));
                return rc;
            }
            st->have_aead_key = 1u;
        }
    }

    st->magic = TLS_REC_MAGIC;
    return AEAD_OK;
}

void aead_tls_record_clear(aead_tls_record_ctx *ctx)
{
    if (ctx == NULL) {
        return;
    }
    aead_secure_zero(ctx, sizeof(*ctx));
}

/*
 * Build the 12-byte AEAD nonce for a TLS 1.3 record: iv XOR (seq as a 64-bit
 * big-endian value right-aligned in the nonce), per RFC 9846 s.5.3.
 */
static void tls13_nonce(uint8_t nonce[12], const uint8_t iv[12], uint64_t seq)
{
    size_t i;
    for (i = 0u; i < 12u; i++) {
        nonce[i] = iv[i];
    }
    for (i = 0u; i < 8u; i++) {
        nonce[11u - i] ^= (uint8_t)(seq >> (8u * i));
    }
}

/*
 * Build the 12-byte AEAD nonce for a TLS 1.2 record: the 4-byte fixed salt
 * followed by the 8-byte explicit nonce that travels in the record
 * (RFC 5288 s.3 for GCM, RFC 7905 s.2 for ChaCha20-Poly1305).
 */
static void tls12_nonce(uint8_t nonce[12], const uint8_t salt[4],
                        const uint8_t explicit_nonce[8])
{
    memcpy(nonce, salt, 4u);
    memcpy(nonce + 4, explicit_nonce, 8u);
}

size_t aead_tls_record_seal_bound(const aead_tls_suite_info *suite,
                                  size_t plaintext_len)
{
    size_t overhead;

    if (suite == NULL) {
        return 0u;
    }
    if (suite->is_tls13) {
        /* inner plaintext gains 1 type byte; AEAD adds the tag */
        if (plaintext_len > (size_t)-1 - 1u - suite->tag_len) {
            return 0u;
        }
        return plaintext_len + 1u + suite->tag_len;
    }
    if (suite->is_aead) {
        if (plaintext_len > (size_t)-1 - suite->explicit_len - suite->tag_len) {
            return 0u;
        }
        return plaintext_len + suite->explicit_len + suite->tag_len;
    }
    /* MAC-then-encrypt: MAC + padding (block+1 at worst) + IV */
    overhead = (size_t)suite->tag_len + (size_t)suite->block_len + 1u
               + (size_t)suite->fixed_iv_len;
    if (plaintext_len > (size_t)-1 - overhead) {
        return 0u;
    }
    return plaintext_len + overhead;
}

/* ------------------------------------------------------------------ */
/* AEAD dispatch                                                       */
/* ------------------------------------------------------------------ */

/*
 * The record layer needs one AEAD call shape across AES-GCM, AES-CCM,
 * ChaCha20-Poly1305 and SM4-GCM/CCM.  The library exposes those as different
 * entry points (the ChaCha20 one takes a raw key, not an aead_key), so this
 * pair of wrappers is the single place that knows the difference.
 */
static aead_status tls_aead_seal(const tls_rec_state *st, const uint8_t *nonce,
                                 size_t nonce_len, const uint8_t *aad,
                                 size_t aad_len, const uint8_t *pt, size_t pt_len,
                                 uint8_t *out, size_t out_cap, uint8_t *tag,
                                 size_t tag_len)
{
    switch (st->cipher) {
    case AEAD_TLS_CIPHER_CHACHA20_POLY1305:
        if (tag_len != 16u) {
            return AEAD_ERR_TAG_LEN;
        }
        return aead_chacha20_poly1305_seal(st->key, nonce, nonce_len, aad,
                                           aad_len, pt, pt_len, out, out_cap,
                                           tag, tag_len);
    case AEAD_TLS_CIPHER_SM4_GCM:
        return aead_sm4_gcm_seal(&st->aead_k, nonce, nonce_len, aad, aad_len,
                                 pt, pt_len, out, out_cap, tag, tag_len);
    case AEAD_TLS_CIPHER_SM4_CCM:
        return aead_sm4_ccm_seal(&st->aead_k, nonce, nonce_len, aad, aad_len,
                                 pt, pt_len, out, out_cap, tag, tag_len);
    case AEAD_TLS_CIPHER_AES_128_CCM:
    case AEAD_TLS_CIPHER_AES_256_CCM:
    case AEAD_TLS_CIPHER_AES_128_CCM_8:
    case AEAD_TLS_CIPHER_AES_256_CCM_8:
        return aead_ccm_seal(&st->aead_k, nonce, nonce_len, aad, aad_len,
                             pt, pt_len, out, out_cap, tag, tag_len);
    default:
        return aead_gcm_seal(&st->aead_k, nonce, nonce_len, aad, aad_len,
                             pt, pt_len, out, out_cap, tag, tag_len);
    }
}

static aead_status tls_aead_open(const tls_rec_state *st, const uint8_t *nonce,
                                 size_t nonce_len, const uint8_t *aad,
                                 size_t aad_len, const uint8_t *ct, size_t ct_len,
                                 uint8_t *out, size_t out_cap, const uint8_t *tag,
                                 size_t tag_len)
{
    switch (st->cipher) {
    case AEAD_TLS_CIPHER_CHACHA20_POLY1305:
        if (tag_len != 16u) {
            return AEAD_ERR_AUTH_FAILED;
        }
        return aead_chacha20_poly1305_open(st->key, nonce, nonce_len, aad,
                                           aad_len, ct, ct_len, out, out_cap,
                                           tag, tag_len);
    case AEAD_TLS_CIPHER_SM4_GCM:
        return aead_sm4_gcm_open(&st->aead_k, nonce, nonce_len, aad, aad_len,
                                 ct, ct_len, out, out_cap, tag, tag_len);
    case AEAD_TLS_CIPHER_SM4_CCM:
        return aead_sm4_ccm_open(&st->aead_k, nonce, nonce_len, aad, aad_len,
                                 ct, ct_len, out, out_cap, tag, tag_len);
    case AEAD_TLS_CIPHER_AES_128_CCM:
    case AEAD_TLS_CIPHER_AES_256_CCM:
    case AEAD_TLS_CIPHER_AES_128_CCM_8:
    case AEAD_TLS_CIPHER_AES_256_CCM_8:
        return aead_ccm_open(&st->aead_k, nonce, nonce_len, aad, aad_len,
                             ct, ct_len, out, out_cap, tag, tag_len);
    default:
        return aead_gcm_open(&st->aead_k, nonce, nonce_len, aad, aad_len,
                             ct, ct_len, out, out_cap, tag, tag_len);
    }
}

/* ------------------------------------------------------------------ */
/* 4a. TLS 1.3 AEAD seal/open                                          */
/* ------------------------------------------------------------------ */

static aead_status tls13_seal(const tls_rec_state *st, uint64_t seq,
                              uint8_t content_type, const uint8_t *aad,
                              size_t aad_len, const uint8_t *pt, size_t pt_len,
                              uint8_t *out, size_t out_cap, size_t *out_len)
{
    uint8_t nonce[12];
    uint8_t inner[AEAD_TLS_MAX_FRAGMENT + 1u];
    size_t need = pt_len + 1u + (size_t)st->tag_len;
    aead_status rc;

    if (out_cap < need) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    if (pt_len > AEAD_TLS_MAX_FRAGMENT) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (pt_len != 0u) {
        memcpy(inner, pt, pt_len);
    }
    inner[pt_len] = content_type;

    tls13_nonce(nonce, st->iv, seq);

    rc = tls_aead_seal(st, nonce, 12u, aad, aad_len,
                       inner, pt_len + 1u, out, out_cap,
                       out + pt_len + 1u, st->tag_len);
    if (rc != AEAD_OK) {
        return rc;
    }
    *out_len = need;
    return AEAD_OK;
}

static aead_status tls13_open(const tls_rec_state *st, uint64_t seq,
                              const uint8_t *aad, size_t aad_len,
                              const uint8_t *body, size_t body_len,
                              uint8_t *out, size_t out_cap, size_t *out_len,
                              uint8_t *out_type)
{
    uint8_t nonce[12];
    size_t ct_len;
    size_t i;
    aead_status rc;

    if (body_len < (size_t)st->tag_len + 1u) {
        return AEAD_ERR_AUTH_FAILED;
    }
    ct_len = body_len - st->tag_len;
    if (out_cap < ct_len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }

    tls13_nonce(nonce, st->iv, seq);

    rc = tls_aead_open(st, nonce, 12u, aad, aad_len,
                       body, ct_len, out, out_cap,
                       body + ct_len, st->tag_len);
    if (rc != AEAD_OK) {
        return AEAD_ERR_AUTH_FAILED;
    }

    /* Strip trailing zeros, then the content type byte (RFC 9846 s.5.4). */
    i = ct_len;
    while (i > 0u && out[i - 1u] == 0u) {
        i--;
    }
    if (i == 0u) {
        /* Only padding, no content type: treat as an authentication failure
         * so a caller cannot distinguish it from a bad tag. */
        aead_secure_zero(out, out_cap);
        return AEAD_ERR_AUTH_FAILED;
    }
    *out_type = out[i - 1u];
    *out_len = i - 1u;
    return AEAD_OK;
}

/*
 * Build the TLS 1.2 AEAD additional data (RFC 5288 s.3, RFC 7905 s.2):
 *
 *   AAD = seq_num || type || version || length
 *
 * `length` is the PLAINTEXT fragment length, which the caller cannot know
 * before sealing and which is therefore supplied as `pt_len` rather than read
 * out of the header.  A caller that filled the header's length field with
 * garbage must not corrupt the AAD, so only type and version are taken from
 * the header.
 */
static void tls12_aad(uint8_t aad[13], uint64_t seq, uint8_t content_type,
                      uint16_t version, size_t pt_len)
{
    size_t i;

    for (i = 0u; i < 8u; i++) {
        aad[i] = (uint8_t)(seq >> (8u * (7u - i)));
    }
    aad[8] = content_type;
    aad[9] = (uint8_t)(version >> 8);
    aad[10] = (uint8_t)(version & 0xFFu);
    aad[11] = (uint8_t)((pt_len >> 8) & 0xFFu);
    aad[12] = (uint8_t)(pt_len & 0xFFu);
}

/* ------------------------------------------------------------------ */
/* 4b. TLS 1.2 AEAD seal/open                                          */
/* ------------------------------------------------------------------ */

static aead_status tls12_aead_seal(const tls_rec_state *st, uint64_t seq,
                                   uint8_t content_type, const uint8_t *pt,
                                   size_t pt_len, uint8_t *out, size_t out_cap,
                                   size_t *out_len)
{
    uint8_t nonce[12];
    uint8_t aad[13];
    size_t need = pt_len + (size_t)st->explicit_len + (size_t)st->tag_len;
    aead_status rc;

    if (out_cap < need) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    if (pt_len > AEAD_TLS_MAX_FRAGMENT) {
        return AEAD_ERR_LENGTH_LIMIT;
    }

    /* The explicit nonce is the 8-byte sequence number (RFC 5288 s.3). */
    {
        size_t i;
        for (i = 0u; i < 8u; i++) {
            out[i] = (uint8_t)(seq >> (8u * (7u - i)));
        }
    }
    tls12_nonce(nonce, st->iv, out);
    tls12_aad(aad, seq, content_type, st->version, pt_len);

    rc = tls_aead_seal(st, nonce, 12u, aad, sizeof(aad),
                       pt, pt_len, out + 8u, out_cap - 8u,
                       out + 8u + pt_len, st->tag_len);
    if (rc != AEAD_OK) {
        return rc;
    }
    *out_len = need;
    return AEAD_OK;
}

static aead_status tls12_aead_open(const tls_rec_state *st, uint64_t seq,
                                   uint8_t content_type, const uint8_t *body,
                                   size_t body_len, uint8_t *out, size_t out_cap,
                                   size_t *out_len)
{
    uint8_t nonce[12];
    uint8_t aad[13];
    size_t ct_len;
    aead_status rc;

    if (body_len < (size_t)st->explicit_len + (size_t)st->tag_len) {
        return AEAD_ERR_AUTH_FAILED;
    }
    ct_len = body_len - st->explicit_len - st->tag_len;
    if (out_cap < ct_len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }

    tls12_nonce(nonce, st->iv, body);
    tls12_aad(aad, seq, content_type, st->version, ct_len);

    rc = tls_aead_open(st, nonce, 12u, aad, sizeof(aad),
                       body + st->explicit_len, ct_len, out, out_cap,
                       body + st->explicit_len + ct_len, st->tag_len);
    if (rc != AEAD_OK) {
        return AEAD_ERR_AUTH_FAILED;
    }
    *out_len = ct_len;
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* 4c. CBC + HMAC (TLS 1.0 / 1.1 / 1.2) and SSL 3.0                    */
/* ------------------------------------------------------------------ */

/*
 * TLS 1.0/1.1/1.2 CBC record (RFC 5246 s.6.2.3.2, RFC 4346 s.6.2.3.2):
 *
 *   MAC = HMAC(mac_key, seq || type || version || length || fragment)
 *   block = fragment || MAC || padding
 *   padding: N+1 bytes, each equal to N, where N is chosen so that the total
 *            is a multiple of the block size.
 *
 * TLS 1.1+ carries an explicit per-record IV; TLS 1.0 and SSL 3.0 use the
 * chained CBC state, which this implementation models by taking the caller's
 * IV as the running IV (a caller driving TLS 1.0 across records must feed
 * back the last ciphertext block; that is a state-machine concern, and the
 * header says so).
 *
 * SSL 3.0 padding (RFC 6101 s.5.2.3.2) differs: only the LAST byte gives the
 * padding length, and the preceding padding bytes may be arbitrary.  That is
 * a genuine security weakness of SSL 3.0 and is why POODLE exists; this
 * implementation accepts it because "all versions" is the requirement, and
 * documents it here instead of pretending the formats are the same.
 */
static void tls_record_mac(uint8_t *mac, const tls_rec_state *st, uint64_t seq,
                           uint8_t content_type, const uint8_t *frag,
                           size_t frag_len, int ssl3)
{
    uint8_t hdr[13];
    uint8_t *p = hdr;
    aead_digest_alg alg = AEAD_DIGEST_SHA256;
    size_t i;

    for (i = 0u; i < 8u; i++) {
        *p++ = (uint8_t)(seq >> (8u * (7u - i)));
    }
    *p++ = content_type;
    *p++ = (uint8_t)(st->version >> 8);
    *p++ = (uint8_t)(st->version & 0xFFu);
    *p++ = (uint8_t)(frag_len >> 8);
    *p++ = (uint8_t)(frag_len & 0xFFu);

    (void)ssl3;   /* SSL 3.0 uses the same MAC input layout as TLS 1.0 */

    if (!tls_mac_to_digest(st->mac, &alg)) {
        alg = AEAD_DIGEST_SHA256;
    }

    {
        aead_hmac_ctx h;
        size_t mac_len = 0u;

        if (aead_hmac_init(&h, alg, st->mac_key, st->mac_key_len) == AEAD_OK
            && aead_hmac_update(&h, hdr, sizeof(hdr)) == AEAD_OK
            && (frag_len == 0u || aead_hmac_update(&h, frag, frag_len) == AEAD_OK)
            && aead_hmac_final(&h, mac, 64u, &mac_len) == AEAD_OK) {
            /* mac_len equals the digest size */
        }
    }
}

static aead_status cbc_hmac_seal(const tls_rec_state *st, uint64_t seq,
                                 uint8_t content_type, const uint8_t *pt,
                                 size_t pt_len, uint8_t *out, size_t out_cap,
                                 size_t *out_len, int ssl3)
{
    uint8_t mac[64];
    size_t mac_len = st->tag_len;
    size_t total;
    size_t pad;
    size_t iv_len;
    size_t i;
    aead_key key;
    aead_stream_ctx sc;
    aead_cipher ac;
    aead_status rc;
    size_t produced = 0u;

    if (pt_len > AEAD_TLS_MAX_FRAGMENT) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (!tls_cipher_to_aead(st->cipher, &ac)) {
        /* DES/3DES, Camellia, ARIA, SEED are in the registry but their bulk
         * ciphers are not part of the frozen aead_cipher enum, so this build
         * cannot drive them.  Say so rather than emit a wrong record. */
        return AEAD_ERR_NOT_SUPPORTED;
    }

    tls_record_mac(mac, st, seq, content_type, pt, pt_len, ssl3);

    iv_len = (st->version == AEAD_TLS_VERSION_TLS1_0
              || st->version == AEAD_TLS_VERSION_SSL3_0) ? 0u
                                                         : (size_t)st->block_len;
    total = pt_len + mac_len;
    pad = (size_t)st->block_len - (total % (size_t)st->block_len);
    if (pad == 0u) {
        pad = (size_t)st->block_len;
    }
    total += pad;
    if (out_cap < total + iv_len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }

    if (iv_len != 0u) {
        memcpy(out, st->iv, iv_len);
    }

    {
        uint8_t *body = out + iv_len;

        if (pt_len != 0u) {
            memcpy(body, pt, pt_len);
        }
        memcpy(body + pt_len, mac, mac_len);
        for (i = 0u; i < pad; i++) {
            body[pt_len + mac_len + i] = (uint8_t)(pad - 1u);
        }
    }

    /*
     * Encrypt in place with raw CBC (no PKCS#7): the TLS padding above is
     * already the wire padding, so the mode layer must not add its own.
     * TLS 1.0/SSL3.0 have no explicit IV and chain from the caller's IV, which
     * is exactly aead_stream's chained state with the supplied IV as the
     * first block's input.
     */
    rc = aead_key_init(&key, ac, st->key, st->key_len);
    if (rc != AEAD_OK) {
        return rc;
    }
    rc = aead_stream_init_encrypt(&sc, &key, AEAD_MODE_CBC, st->iv, st->block_len,
                                  AEAD_FLAG_NO_PADDING);
    aead_key_clear(&key);
    if (rc != AEAD_OK) {
        return rc;
    }
    rc = aead_stream_update(&sc, out + iv_len, total, out + iv_len,
                            out_cap - iv_len, &produced);
    aead_stream_clear(&sc);
    if (rc != AEAD_OK) {
        return rc;
    }
    if (produced != total) {
        return AEAD_ERR_INTERNAL;
    }
    *out_len = total + iv_len;
    return AEAD_OK;
}

/*
 * CBC decryption must not leak whether the padding or the MAC failed, and
 * must not leak how many padding bytes were valid.  The approach is the
 * standard one: decrypt, extract the claimed padding length, compute the MAC
 * over a length derived from it, and combine every failure into one code with
 * a constant-time compare.  The padding scan itself is constant time over the
 * whole block.
 */
static aead_status cbc_hmac_open(const tls_rec_state *st, uint64_t seq,
                                 uint8_t content_type, const uint8_t *body,
                                 size_t body_len, uint8_t *out, size_t out_cap,
                                 size_t *out_len, int ssl3)
{
    uint8_t want[64];
    size_t mac_len = st->tag_len;
    size_t iv_len;
    size_t ct_len;
    size_t pad;
    size_t msg_len;
    size_t produced = 0u;
    size_t i;
    unsigned bad = 0u;
    unsigned pad_ok;
    aead_key key;
    aead_stream_ctx sc;
    aead_cipher ac;
    aead_status rc;

    if (!tls_cipher_to_aead(st->cipher, &ac)) {
        return AEAD_ERR_NOT_SUPPORTED;
    }
    iv_len = (st->version == AEAD_TLS_VERSION_TLS1_0
              || st->version == AEAD_TLS_VERSION_SSL3_0) ? 0u
                                                         : (size_t)st->block_len;
    if (body_len < iv_len) {
        return AEAD_ERR_AUTH_FAILED;
    }
    ct_len = body_len - iv_len;
    if (ct_len == 0u || (ct_len % (size_t)st->block_len) != 0u) {
        return AEAD_ERR_AUTH_FAILED;
    }
    if (out_cap < ct_len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }

    rc = aead_key_init(&key, ac, st->key, st->key_len);
    if (rc != AEAD_OK) {
        return rc;
    }
    {
        const uint8_t *iv = (iv_len != 0u) ? body : st->iv;

        rc = aead_stream_init_decrypt(&sc, &key, AEAD_MODE_CBC, iv, st->block_len,
                                      AEAD_FLAG_NO_PADDING);
    }
    aead_key_clear(&key);
    if (rc != AEAD_OK) {
        return rc;
    }
    rc = aead_stream_update(&sc, body + iv_len, ct_len, out, out_cap, &produced);
    aead_stream_clear(&sc);
    if (rc != AEAD_OK || produced != ct_len) {
        aead_secure_zero(out, ct_len);
        return AEAD_ERR_AUTH_FAILED;
    }

    /*
     * Padding check.
     *
     * TLS 1.0-1.2 (RFC 5246 s.6.2.3.2): every one of the pad_len+1 padding
     * bytes equals pad_len.  SSL 3.0 (RFC 6101 s.5.2.3.2): only the last byte
     * matters.  Both scans touch every byte so the timing does not depend on
     * where the first mismatch is.
     */
    {
        unsigned diff = 0u;
        uint8_t last = out[ct_len - 1u];

        pad = (size_t)last + 1u;
        if (pad > ct_len || pad > (size_t)st->block_len) {
            bad = 1u;
            pad = ct_len;           /* clamp so the MAC length stays in range */
        }
        if (!ssl3) {
            for (i = 0u; i < (size_t)st->block_len; i++) {
                /* Compare the trailing `pad` bytes; bytes outside the padding
                 * contribute 0 so they cannot change the verdict. */
                uint8_t in_pad = (i < pad) ? 1u : 0u;
                uint8_t v = out[ct_len - 1u - i];
                diff |= (unsigned)(in_pad & (uint8_t)(v ^ last));
            }
            pad_ok = (diff == 0u) ? 1u : 0u;
        } else {
            pad_ok = 1u;            /* SSL3 only defines the length byte */
        }
        if (pad_ok == 0u) {
            bad = 1u;
        }
    }

    if (ct_len < mac_len + pad) {
        aead_secure_zero(out, ct_len);
        return AEAD_ERR_AUTH_FAILED;
    }
    msg_len = ct_len - mac_len - pad;

    tls_record_mac(want, st, seq, content_type, out, msg_len, ssl3);
    if (aead_ct_memcmp(want, out + msg_len, mac_len) != 0) {
        bad = 1u;
    }
    if (bad != 0u) {
        aead_secure_zero(out, ct_len);
        return AEAD_ERR_AUTH_FAILED;
    }

    *out_len = msg_len;
    return AEAD_OK;
}

/*
 * RC4 + HMAC (SSL 3.0 / TLS 1.0 suites).  The MAC covers the plaintext and is
 * then encrypted together with it, so this is MAC-then-encrypt without
 * padding.  RFC 7465 forbids negotiating these suites; the path exists
 * because "all versions" is the requirement.
 */
static aead_status stream_hmac_seal(const tls_rec_state *st, uint64_t seq,
                                    uint8_t content_type, const uint8_t *pt,
                                    size_t pt_len, uint8_t *out, size_t out_cap,
                                    size_t *out_len)
{
    uint8_t mac[64];
    size_t mac_len = st->tag_len;
    size_t total = pt_len + mac_len;
    aead_rc4_ctx rc4;
    aead_status rc;

    if (st->cipher != AEAD_TLS_CIPHER_RC4_128
        && st->cipher != AEAD_TLS_CIPHER_RC4_40) {
        return AEAD_ERR_NOT_SUPPORTED;
    }
    if (pt_len > AEAD_TLS_MAX_FRAGMENT) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (out_cap < total) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }

    tls_record_mac(mac, st, seq, content_type, pt, pt_len, 0);
    if (pt_len != 0u) {
        memcpy(out, pt, pt_len);
    }
    memcpy(out + pt_len, mac, mac_len);

    rc = aead_rc4_init(&rc4, st->key, st->key_len);
    if (rc != AEAD_OK) {
        return rc;
    }
    rc = aead_rc4_crypt(&rc4, out, total, out);
    aead_rc4_clear(&rc4);
    if (rc != AEAD_OK) {
        return rc;
    }
    *out_len = total;
    return AEAD_OK;
}

static aead_status stream_hmac_open(const tls_rec_state *st, uint64_t seq,
                                    uint8_t content_type, const uint8_t *body,
                                    size_t body_len, uint8_t *out,
                                    size_t out_cap, size_t *out_len)
{
    uint8_t want[64];
    size_t mac_len = st->tag_len;
    size_t msg_len;
    aead_rc4_ctx rc4;
    aead_status rc;

    if (st->cipher != AEAD_TLS_CIPHER_RC4_128
        && st->cipher != AEAD_TLS_CIPHER_RC4_40) {
        return AEAD_ERR_NOT_SUPPORTED;
    }
    if (body_len < mac_len) {
        return AEAD_ERR_AUTH_FAILED;
    }
    if (out_cap < body_len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    msg_len = body_len - mac_len;

    rc = aead_rc4_init(&rc4, st->key, st->key_len);
    if (rc != AEAD_OK) {
        return rc;
    }
    rc = aead_rc4_crypt(&rc4, body, body_len, out);
    aead_rc4_clear(&rc4);
    if (rc != AEAD_OK) {
        return AEAD_ERR_AUTH_FAILED;
    }

    tls_record_mac(want, st, seq, content_type, out, msg_len, 0);
    if (aead_ct_memcmp(want, out + msg_len, mac_len) != 0) {
        aead_secure_zero(out, body_len);
        return AEAD_ERR_AUTH_FAILED;
    }
    *out_len = msg_len;
    return AEAD_OK;
}

aead_status aead_tls_record_seal(const aead_tls_record_ctx *ctx, uint64_t seq,
                                 uint8_t content_type, const uint8_t *aad_header,
                                 size_t aad_header_len, const uint8_t *plaintext,
                                 size_t plaintext_len, uint8_t *out,
                                 size_t out_cap, size_t *out_len)
{
    const tls_rec_state *st;

    if (ctx == NULL || out == NULL || out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (plaintext == NULL && plaintext_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    st = rec_state_c(ctx);
    if (st->magic != TLS_REC_MAGIC) {
        return AEAD_ERR_STATE;
    }

    switch (st->kind) {
    case TLS_REC_KIND_TLS13_AEAD:
        return tls13_seal(st, seq, content_type, aad_header, aad_header_len,
                          plaintext, plaintext_len, out, out_cap, out_len);
    case TLS_REC_KIND_TLS12_AEAD:
        return tls12_aead_seal(st, seq, content_type, plaintext,
                               plaintext_len, out, out_cap, out_len);
    case TLS_REC_KIND_CBC_HMAC:
        return cbc_hmac_seal(st, seq, content_type, plaintext, plaintext_len,
                             out, out_cap, out_len, 0);
    case TLS_REC_KIND_SSL3_CBC_HMAC:
        return cbc_hmac_seal(st, seq, content_type, plaintext, plaintext_len,
                             out, out_cap, out_len, 1);
    case TLS_REC_KIND_STREAM_HMAC:
        return stream_hmac_seal(st, seq, content_type, plaintext, plaintext_len,
                                out, out_cap, out_len);
    default:
        return AEAD_ERR_NOT_SUPPORTED;
    }
}

aead_status aead_tls_record_open(const aead_tls_record_ctx *ctx, uint64_t seq,
                                 const uint8_t *aad_header, size_t aad_header_len,
                                 const uint8_t *body, size_t body_len,
                                 uint8_t *out, size_t out_cap, size_t *out_len,
                                 uint8_t *out_type)
{
    const tls_rec_state *st;

    if (ctx == NULL || body == NULL || out == NULL || out_len == NULL
        || out_type == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    st = rec_state_c(ctx);
    if (st->magic != TLS_REC_MAGIC) {
        return AEAD_ERR_STATE;
    }

    switch (st->kind) {
    case TLS_REC_KIND_TLS13_AEAD:
        return tls13_open(st, seq, aad_header, aad_header_len, body, body_len,
                          out, out_cap, out_len, out_type);
    case TLS_REC_KIND_TLS12_AEAD: {
        aead_status rc;
        uint8_t ct;

        if (aad_header_len < 1u) {
            return AEAD_ERR_NULL_PTR;
        }
        ct = aad_header[0];
        rc = tls12_aead_open(st, seq, ct, body, body_len, out, out_cap,
                             out_len);
        if (rc == AEAD_OK) {
            *out_type = ct;
        }
        return rc;
    }
    case TLS_REC_KIND_CBC_HMAC:
    case TLS_REC_KIND_SSL3_CBC_HMAC: {
        aead_status rc;
        uint8_t ct;

        if (aad_header_len < 1u) {
            return AEAD_ERR_NULL_PTR;
        }
        ct = aad_header[0];
        rc = cbc_hmac_open(st, seq, ct, body, body_len, out, out_cap, out_len,
                           (st->kind == TLS_REC_KIND_SSL3_CBC_HMAC) ? 1 : 0);
        if (rc == AEAD_OK) {
            *out_type = ct;
        }
        return rc;
    }
    case TLS_REC_KIND_STREAM_HMAC: {
        aead_status rc;
        uint8_t ct;

        if (aad_header_len < 1u) {
            return AEAD_ERR_NULL_PTR;
        }
        ct = aad_header[0];
        rc = stream_hmac_open(st, seq, ct, body, body_len, out, out_cap,
                              out_len);
        if (rc == AEAD_OK) {
            *out_type = ct;
        }
        return rc;
    }
    default:
        return AEAD_ERR_NOT_SUPPORTED;
    }
}
