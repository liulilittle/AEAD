/*
 * aead_ascon.c -- Ascon-AEAD128, NIST SP 800-232 (final, August 2025).
 *
 * PARAMETER SET, NOT THE CAESAR ONE
 *   SP 800-232 standardises Ascon-AEAD128: a 320-bit state, a 128-bit rate, a
 *   192-bit capacity, p[12] for initialisation and finalisation, p[8] between
 *   blocks, and a 128-bit tag.  That is neither the CAESAR-era Ascon-128
 *   (rate 64) nor Ascon-128a (rate 128, p[8] everywhere); this file follows
 *   SP 800-232 and is checked against the NIST KAT file shipped with the
 *   reference implementation (ascon-c crypto_aead/asconaead128/
 *   LWC_AEAD_KAT_128_128.txt).
 *
 * STATE AND CONVENTIONS
 *   Five 64-bit words x[0..4].  Bytes are little-endian within each word, so
 *   the rate part is x[0] (bytes 0..7) followed by x[1] (bytes 8..15).
 *
 *   IV (SP 800-232 5.2 / the reference implementation's constants):
 *     IV = (variant << 0) | (a << 16) | (b << 20) | (tag_bits << 24)
 *          | (rate_bytes << 40)
 *   with variant = 1 (AEAD), a = 12, b = 8, tag_bits = 128, rate_bytes = 16,
 *   which evaluates to 0x00001000808c0001.
 *
 *   Initialisation:  x = IV || K || N;  p[12];  x[3] ^= K0; x[4] ^= K1.
 *   AAD:             absorb 16-byte blocks with p[8]; the final partial block
 *                    is padded with 0x01 and the last byte ORed with 0x80.
 *   Domain split:    x[4] ^= 0x8000000000000000.
 *   Plaintext:       absorb 16-byte blocks with p[8]; the final partial block
 *                    is padded the same way.
 *   Finalisation:    x[2] ^= K0; x[3] ^= K1; p[12]; x[3] ^= K0; x[4] ^= K1;
 *                    tag = x[3] || x[4].
 *
 *   The reference implementation's PAD(i) = 0x01 << (8i) and DSEP() =
 *   0x80 << 56 are reproduced exactly by ascon_pad() and the domain constant.
 *
 * Copyright waived (CC0-1.0).
 */

#include <aead/aead_aead_extra.h>

#include "../core/aead_ascon_internal.h"
#include "aead_extra_internal.h"
#include "aead_modes_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define ASCON_KEY_BYTES   16u
#define ASCON_NONCE_BYTES 16u
#define ASCON_TAG_BYTES   16u
#define ASCON_RATE        16u
#define ASCON_MAX_LEN     (((uint64_t)1u << 61) - 1u) /* SP 800-232 5.2 */

/*
 * SP 800-232 5.2 initialisation vector, spelled out from its fields so the
 * value cannot drift:
 *   variant 1 (AEAD) | a = 12 rounds | b = 8 rounds | tag 128 bits |
 *   rate 16 bytes.
 * That is 0x00010000808C0001; the reference implementation's ASCON_128A_IV
 * macro computes the same number.
 */
#define ASCON_AEAD128_IV                                                     \
    (((uint64_t)1u << 0) | ((uint64_t)12u << 16) | ((uint64_t)8u << 20)      \
     | ((uint64_t)128u << 24) | ((uint64_t)16u << 40))

/* Domain separation bit (SP 800-232 5.2: "x4 ^= 2^63"). */
#define ASCON_DSEP 0x8000000000000000ull

/* ------------------------------------------------------------------ */
/* Permutation                                                         */
/* ------------------------------------------------------------------ */
/*
 * ascon_round / ASCON_RC / P12() / P8() used to live here.  They now live in
 * src/core/aead_ascon_internal.h because Ascon-Hash256 (the digest layer) drives
 * the same permutation: one implementation, two callers.  Only the names are
 * longer: aead_ascon_p12() and aead_ascon_p8() are the same functions,
 * byte for byte, as the local P12/P8 they replace.
 */

/* ------------------------------------------------------------------ */
/* Byte helpers (little-endian words, SP 800-232 4.1)                   */
/* ------------------------------------------------------------------ */

static uint64_t ascon_load64(const uint8_t *p)
{
    return aead_load_le64(p);
}

static void ascon_store64(uint8_t *p, uint64_t v)
{
    aead_store_le64(p, v);
}

/* Load 0 < n <= 8 bytes little-endian into the low n bytes of a word. */
static uint64_t ascon_load_partial(const uint8_t *p, size_t n)
{
    uint64_t v = 0u;
    size_t i;

    for (i = 0u; i < n; i++) {
        v |= (uint64_t)p[i] << (8u * (unsigned)i);
    }
    return v;
}

/* Store the low n bytes of a word, little-endian. */
static void ascon_store_partial(uint8_t *p, uint64_t v, size_t n)
{
    size_t i;

    for (i = 0u; i < n; i++) {
        p[i] = (uint8_t)(v >> (8u * (unsigned)i));
    }
}

/* SP 800-232 padding: 0x01 followed by zeros, i.e. PAD(i) = 0x01 << 8i. */
static uint64_t ascon_pad(size_t i)
{
    return (uint64_t)0x01u << (8u * (unsigned)i);
}

/* ------------------------------------------------------------------ */
/* Core                                                                */
/* ------------------------------------------------------------------ */

/*
 * Absorb the associated data (SP 800-232 5.2, "associated data processing").
 * Only called when ad_len != 0; the reference implementation skips the whole
 * block for empty AAD, which matters because the padding byte would otherwise
 * be absorbed.
 */
static void ascon_absorb_ad(uint64_t x[5], const uint8_t *ad, size_t ad_len)
{
    while (ad_len >= ASCON_RATE) {
        x[0] ^= ascon_load64(ad);
        x[1] ^= ascon_load64(ad + 8);
        aead_ascon_p8(x);
        ad += ASCON_RATE;
        ad_len -= ASCON_RATE;
    }
    if (ad_len >= 8u) {
        x[0] ^= ascon_load64(ad);
        x[1] ^= ascon_load_partial(ad + 8, ad_len - 8u);
        x[1] ^= ascon_pad(ad_len - 8u);
    } else {
        x[0] ^= ascon_load_partial(ad, ad_len);
        x[0] ^= ascon_pad(ad_len);
    }
    aead_ascon_p8(x);
}

static void ascon_init(uint64_t x[5], const uint8_t *key, const uint8_t *nonce)
{
    x[0] = ASCON_AEAD128_IV;
    x[1] = ascon_load64(key);
    x[2] = ascon_load64(key + 8);
    x[3] = ascon_load64(nonce);
    x[4] = ascon_load64(nonce + 8);
    aead_ascon_p12(x);
    x[3] ^= ascon_load64(key);
    x[4] ^= ascon_load64(key + 8);
}

static void ascon_finalize(uint64_t x[5], const uint8_t *key, uint8_t tag[16])
{
    x[2] ^= ascon_load64(key);
    x[3] ^= ascon_load64(key + 8);
    aead_ascon_p12(x);
    x[3] ^= ascon_load64(key);
    x[4] ^= ascon_load64(key + 8);
    ascon_store64(tag, x[3]);
    ascon_store64(tag + 8, x[4]);
}

/* Encrypt in place-ish: out may alias in. */
static void ascon_encrypt(uint64_t x[5], const uint8_t *in, uint8_t *out,
                          size_t len)
{
    while (len >= ASCON_RATE) {
        uint64_t m0 = ascon_load64(in);
        uint64_t m1 = ascon_load64(in + 8);

        x[0] ^= m0;
        x[1] ^= m1;
        ascon_store64(out, x[0]);
        ascon_store64(out + 8, x[1]);
        aead_ascon_p8(x);
        in += ASCON_RATE;
        out += ASCON_RATE;
        len -= ASCON_RATE;
    }
    if (len >= 8u) {
        uint64_t m0 = ascon_load64(in);
        uint64_t m1 = ascon_load_partial(in + 8, len - 8u);

        x[0] ^= m0;
        x[1] ^= m1;
        ascon_store64(out, x[0]);
        ascon_store_partial(out + 8, x[1], len - 8u);
        x[1] ^= ascon_pad(len - 8u);
    } else if (len != 0u) {
        uint64_t m0 = ascon_load_partial(in, len);

        x[0] ^= m0;
        ascon_store_partial(out, x[0], len);
        x[0] ^= ascon_pad(len);
    } else {
        /* Empty plaintext still absorbs the padding byte (SP 800-232 5.2). */
        x[0] ^= ascon_pad(0u);
    }
}

/* Decrypt.  out may alias in. */
static void ascon_decrypt(uint64_t x[5], const uint8_t *in, uint8_t *out,
                          size_t len)
{
    while (len >= ASCON_RATE) {
        uint64_t c0 = ascon_load64(in);
        uint64_t c1 = ascon_load64(in + 8);
        uint64_t m0 = x[0] ^ c0;
        uint64_t m1 = x[1] ^ c1;

        ascon_store64(out, m0);
        ascon_store64(out + 8, m1);
        x[0] = c0;
        x[1] = c1;
        aead_ascon_p8(x);
        in += ASCON_RATE;
        out += ASCON_RATE;
        len -= ASCON_RATE;
    }
    if (len >= 8u) {
        uint64_t c0 = ascon_load64(in);
        uint64_t c1 = ascon_load_partial(in + 8, len - 8u);
        uint64_t m0 = x[0] ^ c0;
        uint64_t m1 = x[1] ^ c1;
        /* Only the first len-8 bytes of x[1] are replaced by ciphertext; the
         * remaining bytes stay as the state had them and then get padded. */
        uint64_t keep = x[1] & ~((len - 8u >= 8u)
                                 ? ~(uint64_t)0u
                                 : (((uint64_t)1u << (8u * (unsigned)(len - 8u)))
                                    - 1u));

        ascon_store64(out, m0);
        ascon_store_partial(out + 8, m1, len - 8u);
        x[0] = c0;
        x[1] = keep | c1;
        x[1] ^= ascon_pad(len - 8u);
    } else if (len != 0u) {
        uint64_t c0 = ascon_load_partial(in, len);
        uint64_t m0 = x[0] ^ c0;
        uint64_t keep = x[0] & ~(((uint64_t)1u << (8u * (unsigned)len)) - 1u);

        ascon_store_partial(out, m0, len);
        x[0] = keep | c0;
        x[0] ^= ascon_pad(len);
    } else {
        x[0] ^= ascon_pad(0u);
    }
}

/* ------------------------------------------------------------------ */
/* Entry points                                                        */
/* ------------------------------------------------------------------ */

static aead_status ascon_validate(int decrypt,
                                  const uint8_t *key, size_t key_len,
                                  const uint8_t *nonce, size_t nonce_len,
                                  const uint8_t *aad, size_t aad_len,
                                  const uint8_t *in, size_t in_len,
                                  uint8_t *out, size_t out_cap,
                                  const uint8_t *tag, size_t tag_len)
{
    if (key == NULL || tag == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (nonce == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (aad == NULL && aad_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (in == NULL && in_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (key_len != ASCON_KEY_BYTES) {
        return AEAD_ERR_KEY_LEN;
    }
    if (nonce_len != ASCON_NONCE_BYTES) {
        return AEAD_ERR_NONCE_LEN;
    }
    if (tag_len != ASCON_TAG_BYTES) {
        return AEAD_ERR_TAG_LEN;
    }
    if (AEAD_LEN_EXCEEDS(aad_len, ASCON_MAX_LEN) || AEAD_LEN_EXCEEDS(in_len, ASCON_MAX_LEN)) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (out == NULL) {
        if (!decrypt) {
            return AEAD_ERR_NULL_PTR;
        }
    } else if (out_cap < in_len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    if (out != NULL) {
        if (aead_partial_overlap(out, in_len, in, in_len)
            || aead_ranges_overlap(out, in_len, tag, tag_len)
            || aead_ranges_overlap(out, in_len, aad, aad_len)) {
            return AEAD_ERR_OVERLAP;
        }
    }
    if (aead_ranges_overlap(aad, aad_len, tag, tag_len)) {
        return AEAD_ERR_OVERLAP;
    }
    return AEAD_OK;
}

aead_status aead_extra_ascon_seal(const uint8_t *key, size_t key_len,
                                  const uint8_t *nonce, size_t nonce_len,
                                  const uint8_t *aad, size_t aad_len,
                                  const uint8_t *in, size_t in_len,
                                  uint8_t *out, size_t out_cap,
                                  uint8_t *tag, size_t tag_len)
{
    uint64_t x[5];
    aead_status st;

    st = ascon_validate(0, key, key_len, nonce, nonce_len, aad, aad_len, in,
                        in_len, out, out_cap, tag, tag_len);
    if (st != AEAD_OK) {
        return st;
    }

    ascon_init(x, key, nonce);
    if (aad_len != 0u) {
        ascon_absorb_ad(x, aad, aad_len);
    }
    x[4] ^= ASCON_DSEP;
    ascon_encrypt(x, in, out, in_len);
    ascon_finalize(x, key, tag);

    aead_secure_zero(x, sizeof(x));
    return AEAD_OK;
}

aead_status aead_extra_ascon_open(const uint8_t *key, size_t key_len,
                                  const uint8_t *nonce, size_t nonce_len,
                                  const uint8_t *aad, size_t aad_len,
                                  const uint8_t *in, size_t in_len,
                                  uint8_t *out, size_t out_cap,
                                  const uint8_t *tag, size_t tag_len)
{
    uint64_t x[5];
    uint8_t expected[16];
    int verify_only;
    aead_status st;

    st = ascon_validate(1, key, key_len, nonce, nonce_len, aad, aad_len, in,
                        in_len, out, out_cap, tag, tag_len);
    if (st != AEAD_OK) {
        return st;
    }
    verify_only = (out == NULL);

    ascon_init(x, key, nonce);
    if (aad_len != 0u) {
        ascon_absorb_ad(x, aad, aad_len);
    }
    x[4] ^= ASCON_DSEP;

    if (!verify_only) {
        ascon_decrypt(x, in, out, in_len);
    } else {
        /* Verify-only: advance the state exactly as decryption would, but into
         * a bounded scratch buffer. */
        uint8_t scratch[64];
        size_t off = 0u;

        while (off < in_len) {
            size_t n = in_len - off;

            if (n > sizeof(scratch)) {
                n = sizeof(scratch);
            }
            ascon_decrypt(x, in + off, scratch, n);
            aead_secure_zero(scratch, sizeof(scratch));
            off += n;
        }
    }

    ascon_finalize(x, key, expected);
    aead_secure_zero(x, sizeof(x));

    if (aead_tag_equal(tag, expected, ASCON_TAG_BYTES) != 0) {
        aead_secure_zero(expected, sizeof(expected));
        if (!verify_only) {
            aead_secure_zero(out, out_cap);
        }
        return AEAD_ERR_AUTH_FAILED;
    }
    aead_secure_zero(expected, sizeof(expected));
    return AEAD_OK;
}
