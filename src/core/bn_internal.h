/*
 * bn_internal.h -- private fixed-width big unsigned integers for RSA and DSA.
 *
 * NOT installed and NOT part of the ABI.  Declared here so that the portable
 * public-key code in src/soft (bn_soft.c, rsa_soft.c, dsa_soft.c) can share
 * one arithmetic layer, and so the unit tests can reach it.
 *
 * Representation: little-endian limbs of uint64_t.  `n` is the number of
 * significant limbs (no leading zero limb), so a value is always in
 * {0, 1, ..., 2^(64n)-1}.  The struct has a fixed footprint, so no routine
 * here allocates.
 *
 * Constant-time rules:
 *   - aead_bn_modpow_ct() is the only modular exponentiation used with a
 *     secret exponent.  It is a fixed-iteration Montgomery ladder: every bit
 *     of the exponent window performs exactly two Montgomery multiplications
 *     and one masked swap, with no secret-dependent branch or early exit.
 *   - aead_bn_cmp_n(), aead_bn_sub(), aead_bn_mod(), aead_bn_mod_u64_small()
 *     and the modular-subtraction helper are branch-free for fixed n.
 *   - Routine lengths (n) are public; only the values may be secret, and no
 *     routine here branches on a value.
 *   - The variable-time helpers (aead_bn_divmod, aead_bn_gcd, aead_bn_modpow_pub,
 *     aead_bn_gen_prime, aead_bn_is_probable_prime) must only be used on
 *     public data (moduli, exponents of public keys).
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_BN_INTERNAL_H
#define AEAD_BN_INTERNAL_H

#include <aead/aead_common.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 8192 bits maximum: RSA-4096 needs 64 limbs, products need 128. */
#define AEAD_BN_LIMBS 128u
#define AEAD_BN_BYTES (AEAD_BN_LIMBS * 8u)

typedef struct aead_bn {
    uint64_t w[AEAD_BN_LIMBS];
    uint32_t n; /* significant limbs; 0 means zero */
} aead_bn;

typedef struct aead_bn_mont {
    aead_bn  m;      /* odd modulus, normal form, n limbs */
    uint64_t n0inv;  /* -m[0]^-1 mod 2^64 */
    uint32_t n;      /* m.n, >= 1 */
} aead_bn_mont;

/* ------------------------------------------------------------------ */
/* CSPRNG (BCryptGenRandom / getrandom / urandom).                     */
/* aead_bn_random() honours the process-wide hook installed by         */
/* aead_pubkey_set_rng(), which the public header documents as         */
/* covering key generation, OAEP, PSS signing, DSA parameters and      */
/* prime generation.  It returns 0 on success, -1 when no entropy      */
/* source is available.                                                */
/* ------------------------------------------------------------------ */
typedef aead_status (*aead_bn_rng_fn)(uint8_t *out, size_t len);
void aead_bn_set_rng(aead_bn_rng_fn fn);
int  aead_bn_random(uint8_t *out, size_t len);

/* ------------------------------------------------------------------ */
/* Basic housekeeping                                                  */
/* ------------------------------------------------------------------ */
void     aead_bn_zero(aead_bn *a);
void     aead_bn_set_u64(aead_bn *a, uint64_t v);
void     aead_bn_copy(aead_bn *r, const aead_bn *a);
uint32_t aead_bn_norm(aead_bn *a);                 /* trims; returns new n  */
int      aead_bn_is_zero(const aead_bn *a);        /* constant time in n=1? */
int      aead_bn_is_one(const aead_bn *a);
int      aead_bn_is_even(const aead_bn *a);
uint32_t aead_bn_bits(const aead_bn *a);
int      aead_bn_bit(const aead_bn *a, uint32_t i);
void     aead_bn_set_bit(aead_bn *a, uint32_t i);
uint32_t aead_bn_trailing_zeros(const aead_bn *a);
int      aead_bn_cmp(const aead_bn *a, const aead_bn *b);
int      aead_bn_cmp_n(const aead_bn *a, const aead_bn *b, uint32_t n);

/* ------------------------------------------------------------------ */
/* Arithmetic                                                          */
/* ------------------------------------------------------------------ */
uint32_t aead_bn_add(aead_bn *r, const aead_bn *a, const aead_bn *b);
uint32_t aead_bn_sub(aead_bn *r, const aead_bn *a, const aead_bn *b);
void     aead_bn_mul(aead_bn *r, const aead_bn *a, const aead_bn *b);
void     aead_bn_shl(aead_bn *r, const aead_bn *a, uint32_t bits);
void     aead_bn_shr(aead_bn *r, const aead_bn *a, uint32_t bits);

/* r = a mod m, fixed iteration count derived from a->n (public). */
void aead_bn_mod(aead_bn *r, const aead_bn *a, const aead_bn *m);

/* q = a / b, r = a % b; either output may be NULL.  b must be non-zero. */
void aead_bn_divmod(aead_bn *q, aead_bn *r, const aead_bn *a,
                    const aead_bn *b);

/* a mod m for m < 2^32; fixed iteration count over a->n limbs. */
uint32_t aead_bn_mod_u64_small(const aead_bn *a, uint32_t m);

/* q = a / d, rem = a % d, for 0 < d < 2^32. */
void aead_bn_divmod_u64(aead_bn *q, uint32_t *rem, const aead_bn *a,
                        uint32_t d);

/* gcd(a,b); variable time, public inputs only. */
void aead_bn_gcd(aead_bn *r, const aead_bn *a, const aead_bn *b);

/* r = a^-1 mod p for an odd prime p, constant-time (Fermat ladder). */
void aead_bn_modinv_prime(aead_bn *r, const aead_bn *a, const aead_bn *p);

/* ------------------------------------------------------------------ */
/* Byte conversion                                                     */
/* ------------------------------------------------------------------ */
/* Big-endian.  from_be never fails when len <= AEAD_BN_BYTES. */
void   aead_bn_from_be(aead_bn *r, const uint8_t *in, size_t len);
/* Minimal-length big-endian.  Returns bytes written, or 0 when cap too small. */
size_t aead_bn_to_be(uint8_t *out, size_t cap, const aead_bn *a);
/* Exactly `len` bytes, zero padded on the left.  0 on success, -1 if the
 * value does not fit in `len` bytes. */
int    aead_bn_to_be_fixed(uint8_t *out, size_t len, const aead_bn *a);

/* ------------------------------------------------------------------ */
/* Montgomery arithmetic                                               */
/* ------------------------------------------------------------------ */
/* Returns 0 on success, -1 when m is zero or even (Montgomery requires odd). */
int  aead_bn_mont_init(aead_bn_mont *mc, const aead_bn *m);
/* r = a*b*R^-1 mod m.  a and b must be reduced (< m).  Constant time. */
void aead_bn_mont_mul(aead_bn *r, const aead_bn *a, const aead_bn *b,
                      const aead_bn_mont *mc);
/* r = a mod m converted to Montgomery form. */
void aead_bn_mont_to(aead_bn *r, const aead_bn *a, const aead_bn_mont *mc);
/* r = a*R^-1 mod m, i.e. back to ordinary form. */
void aead_bn_mont_from(aead_bn *r, const aead_bn *a, const aead_bn_mont *mc);

/* Constant-time modular exponentiation, secret exponent.
 * Iterates exactly `exp_bits` bits of `exp` (which must be < 2^exp_bits).
 * base may be any value < m; exp may be any value < 2^exp_bits. */
void aead_bn_modpow_ct(aead_bn *r, const aead_bn *base, const aead_bn *exp,
                       uint32_t exp_bits, const aead_bn_mont *mc);

/* Variable-time modular exponentiation for public exponents. */
void aead_bn_modpow_pub(aead_bn *r, const aead_bn *base, const aead_bn *exp,
                        const aead_bn_mont *mc);

/* ------------------------------------------------------------------ */
/* Prime generation (variable time, public output)                     */
/* ------------------------------------------------------------------ */
/* Miller-Rabin with `rounds` random bases, plus trial division by all
 * primes below 10000.  Returns 1 for "probably prime", 0 otherwise. */
int aead_bn_is_probable_prime(const aead_bn *n, unsigned rounds);

/* Random probable prime of exactly `bits` bits (top two bits and the low
 * bit are set).  Returns 0 on success, -1 on RNG failure. */
int aead_bn_gen_prime(aead_bn *p, uint32_t bits, unsigned rounds);

/* ------------------------------------------------------------------ */
/* Shared DER / PEM helpers for the public-key codecs                  */
/*                                                                     */
/* These are implemented once in rsa_soft.c and used by dsa_soft.c so   */
/* that both codecs share one DER implementation.  They are internal    */
/* and never installed.                                                 */
/* ------------------------------------------------------------------ */

#define AEAD_DER_MAX_HEADER 6u

typedef struct aead_der {
    uint8_t *p;
    size_t   cap;
    size_t   len;
    int      err;   /* 0 = ok, -1 = overflow */
} aead_der;

typedef struct aead_der_rd {
    const uint8_t *p;
    size_t         len;
    size_t         pos;
    int            err;
} aead_der_rd;

void   aead_der_init(aead_der *d, uint8_t *buf, size_t cap);
void   aead_der_u8(aead_der *d, unsigned v);
void   aead_der_bytes(aead_der *d, const void *p, size_t n);
size_t aead_der_mark(const aead_der *d);
/* Wrap everything written since `mark` in `tag` + DER length. */
void   aead_der_wrap(aead_der *d, size_t mark, unsigned tag);
/* Wrap a caller-supplied block: emits tag/len/content into `d`. */
void   aead_der_tlv(aead_der *d, unsigned tag, const void *content, size_t n);
/* Emit an INTEGER from a big-endian magnitude (leading zeros stripped). */
void   aead_der_int(aead_der *d, const uint8_t *be, size_t len);

void   aead_der_rd_init(aead_der_rd *r, const uint8_t *p, size_t len);
/* Read one TLV at the cursor.  Returns 0 and advances on success, -1 on a
 * malformed or truncated encoding. */
int    aead_der_rd_tlv(aead_der_rd *r, unsigned *tag, const uint8_t **content,
                       size_t *clen);
/* Non-advancing peek at the next tag; -1 when exhausted or malformed. */
int    aead_der_rd_peek(const aead_der_rd *r);
/* Decode an INTEGER body into `out` (right-aligned, zero padded).  Returns 0
 * on success, -1 on a negative or over-long value. */
int    aead_der_rd_uint(const uint8_t *content, size_t clen, uint8_t *out,
                        size_t out_len);

/* Base64 / PEM.  The encoder writes `cols`-column lines separated by "\r\n"
 * and NUL-terminates; the decoder ignores all whitespace. */
size_t aead_b64_encode(const uint8_t *in, size_t len, char *out, size_t cap);
int    aead_b64_decode(const char *in, uint8_t *out, size_t cap,
                       size_t *out_len);
/* PEM body only (no armour).  Returns encoded length or 0. */
size_t aead_pem_body(const uint8_t *der, size_t der_len, char *out,
                     size_t cap);
/* Decode the body of the PEM block whose label is label. */
aead_status aead_pem_decode(const char *pem, const char *label, uint8_t *out,
                            size_t cap, size_t *out_len);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_BN_INTERNAL_H */

