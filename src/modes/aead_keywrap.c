/*
 * aead_keywrap.c -- AES Key Wrap (RFC 3394) and Key Wrap with Padding
 * (RFC 5649).
 *
 * The KEK is expanded with aead_key_init_ex() (AEAD_BACKEND_AUTO) and the
 * block primitive is the public aead_aes_encrypt_block()/decrypt_block(), so
 * the whole backend ladder (AES-NI, VAES, ARMv8 CE, portable) applies without
 * this file knowing anything about it.
 *
 * Both algorithms are the same six-round permutation over 64-bit semi-blocks;
 * they differ only in the initial value:
 *
 *   RFC 3394  A0 = 0xA6A6A6A6A6A6A6A6, plaintext is an exact number of
 *             8-byte blocks, n >= 2.
 *   RFC 5649  A0 = 0xA65959A6 || MLI (real plaintext length, big-endian),
 *             plaintext zero-padded to 8 bytes, n >= 1.  For n == 1 the wrap
 *             degenerates to a single AES block (RFC 5649 4.1).
 *
 * Unwrap recomputes the IV and compares it in constant time.  On any failure
 * the whole output capacity is zeroised (no plaintext oracle) and
 * AEAD_ERR_AUTH_FAILED is returned; a wrong KEK, a modified ciphertext and a
 * bad length field are therefore indistinguishable.
 *
 * Copyright waived (CC0-1.0).
 */
#include <aead/aead_keywrap.h>
#include <aead/aead_aes.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define KW_IV      0xA6A6A6A6A6A6A6A6u
#define KWP_AIV_HI 0xA65959A6u

static aead_cipher kw_cipher(size_t kek_len)
{
    switch (kek_len) {
    case 16u: return AEAD_CIPHER_AES_128;
    case 24u: return AEAD_CIPHER_AES_192;
    case 32u: return AEAD_CIPHER_AES_256;
    default:  return AEAD_CIPHER_NONE;
    }
}

static void put_be64(uint8_t out[8], uint64_t v)
{
    int i;

    for (i = 7; i >= 0; --i) {
        out[i] = (uint8_t)(v & 0xFFu);
        v >>= 8;
    }
}

static uint64_t get_be64(const uint8_t in[8])
{
    uint64_t v = 0u;
    int i;

    for (i = 0; i < 8; ++i) {
        v = (v << 8) | (uint64_t)in[i];
    }
    return v;
}

/* 1 when [a, a+alen) and [b, b+blen) partially overlap (exact equality is
 * allowed, handled by the callers). */
static int kw_partial_overlap(const uint8_t *a, size_t alen,
                              const uint8_t *b, size_t blen)
{
    if (a == b || alen == 0u || blen == 0u) {
        return 0;
    }
    if (a < b) {
        return (a + alen) > b;
    }
    return (b + blen) > a;
}

/* Wrap `n` 8-byte blocks starting at `in` with initial value `iv`, writing
 * `1 + n` blocks at `out`.  `in` and `out` may be equal (then the caller has
 * already left room by shifting). */
static aead_status kw_wrap_blocks(const aead_key *key, uint64_t iv,
                                  const uint8_t *in, size_t n, uint8_t *out)
{
    uint8_t a[8];
    uint8_t b[16];
    size_t i;
    unsigned j;
    aead_status st;

    put_be64(a, iv);
    if (in != out) {
        memmove(out + 8, in, n * 8u);
    }
    for (j = 0; j < 6u; ++j) {
        for (i = 0; i < n; ++i) {
            uint64_t t = (uint64_t)n * (uint64_t)j + (uint64_t)i + 1u;

            memcpy(b, a, 8u);
            memcpy(b + 8, out + 8u + i * 8u, 8u);
            st = aead_aes_encrypt_block(key, b, b);
            if (st != AEAD_OK) {
                return st;
            }
            put_be64(a, get_be64(b) ^ t);
            memcpy(out + 8u + i * 8u, b + 8, 8u);
        }
    }
    memcpy(out, a, 8u);
    aead_secure_zero(b, sizeof(b));
    return AEAD_OK;
}

/* Inverse of kw_wrap_blocks(): `in` holds 1 + n blocks, `out` receives the n
 * plaintext blocks (in and out may be equal) and `*iv_out` the recovered IV. */
static aead_status kw_unwrap_blocks(const aead_key *key,
                                    const uint8_t *in, size_t n,
                                    uint8_t *out, uint64_t *iv_out)
{
    uint8_t a[8];
    uint8_t b[16];
    size_t i;
    unsigned j;
    aead_status st;

    memcpy(a, in, 8u);
    if (in != out) {
        memmove(out, in + 8, n * 8u);
    } else {
        memmove(out, out + 8, n * 8u);
    }
    for (j = 6u; j-- > 0u;) {
        for (i = n; i-- > 0u;) {
            uint64_t t = (uint64_t)n * (uint64_t)j + (uint64_t)i + 1u;

            put_be64(b, get_be64(a) ^ t);
            memcpy(b + 8, out + i * 8u, 8u);
            st = aead_aes_decrypt_block(key, b, b);
            if (st != AEAD_OK) {
                return st;
            }
            memcpy(a, b, 8u);
            memcpy(out + i * 8u, b + 8, 8u);
        }
    }
    *iv_out = get_be64(a);
    aead_secure_zero(b, sizeof(b));
    return AEAD_OK;
}

size_t aead_aes_kw_wrapped_len(size_t in_len)
{
    if (in_len < 16u || (in_len % 8u) != 0u || in_len > (SIZE_MAX - 8u)) {
        return 0u;
    }
    return in_len + 8u;
}

size_t aead_aes_kwp_wrapped_len(size_t in_len)
{
    size_t blocks;

    if (in_len == 0u || in_len > 0xFFFFFFFFu) {
        return 0u;
    }
    /* Compute the block count without `in_len + 7`, which wraps on a 32-bit
     * size_t for in_len above 0xFFFFFFF8 and would report a tiny wrapped
     * length for an input the caller believes is nearly 4 GiB.  The extra
     * byte is folded into the ceiling division instead. */
    blocks = in_len / 8u;
    if ((in_len % 8u) != 0u) {
        blocks++;
    }
    if (blocks > (SIZE_MAX / 8u) - 1u) {
        return 0u;
    }
    return blocks * 8u + 8u;
}

aead_status aead_aes_kw_wrap(const uint8_t *kek, size_t kek_len,
                             const uint8_t *in, size_t in_len,
                             uint8_t *out, size_t out_cap, size_t *out_len)
{
    aead_key key;
    aead_status st;
    size_t want = aead_aes_kw_wrapped_len(in_len);
    size_t n;

    if (kek == NULL || in == NULL || out == NULL || out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (kw_cipher(kek_len) == AEAD_CIPHER_NONE) {
        return AEAD_ERR_KEY_LEN;
    }
    if (want == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (out_cap < want) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    if (kw_partial_overlap(in, in_len, out, want)) {
        return AEAD_ERR_OVERLAP;
    }
    n = want / 8u - 1u;
    st = aead_key_init_ex(&key, kw_cipher(kek_len), kek, kek_len,
                          AEAD_BACKEND_AUTO);
    if (st != AEAD_OK) {
        return st;
    }
    if (in == out) {
        memmove(out + 8, out, in_len);
        st = kw_wrap_blocks(&key, KW_IV, out + 8, n, out);
    } else {
        st = kw_wrap_blocks(&key, KW_IV, in, n, out);
    }
    aead_key_clear(&key);
    if (st == AEAD_OK) {
        *out_len = want;
    }
    return st;
}

aead_status aead_aes_kwp_wrap(const uint8_t *kek, size_t kek_len,
                              const uint8_t *in, size_t in_len,
                              uint8_t *out, size_t out_cap, size_t *out_len)
{
    aead_key key;
    aead_status st;
    size_t want = aead_aes_kwp_wrapped_len(in_len);
    size_t n;
    size_t rem;
    size_t plain;
    uint64_t iv;

    if (kek == NULL || in == NULL || out == NULL || out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (kw_cipher(kek_len) == AEAD_CIPHER_NONE) {
        return AEAD_ERR_KEY_LEN;
    }
    if (want == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (out_cap < want) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    if (kw_partial_overlap(in, in_len, out, want)) {
        return AEAD_ERR_OVERLAP;
    }
    n = want / 8u - 1u;
    rem = in_len % 8u;
    plain = n * 8u;
    iv = ((uint64_t)KWP_AIV_HI << 32) | (uint64_t)in_len;

    st = aead_key_init_ex(&key, kw_cipher(kek_len), kek, kek_len,
                          AEAD_BACKEND_AUTO);
    if (st != AEAD_OK) {
        return st;
    }
    if (n == 1u) {
        uint8_t b[16];

        put_be64(b, iv);
        memcpy(b + 8, in, in_len);
        memset(b + 8 + in_len, 0, 8u - in_len);
        st = aead_aes_encrypt_block(&key, b, out);
        aead_secure_zero(b, sizeof(b));
    } else {
        if (in == out) {
            memmove(out + 8, out, in_len);
        } else {
            memmove(out + 8, in, in_len);
        }
        memset(out + 8 + in_len, 0, plain - in_len);
        (void)rem;
        st = kw_wrap_blocks(&key, iv, out + 8, n, out);
    }
    aead_key_clear(&key);
    if (st == AEAD_OK) {
        *out_len = want;
    }
    return st;
}

static aead_status kw_unwrap_impl(const uint8_t *kek, size_t kek_len,
                                  const uint8_t *in, size_t in_len,
                                  uint8_t *out, size_t out_cap,
                                  size_t *out_len, int padded)
{
    aead_key key;
    aead_status st;
    uint64_t iv = 0u;
    size_t n;
    size_t produced;
    size_t writable;

    if (kek == NULL || in == NULL || out == NULL || out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (kw_cipher(kek_len) == AEAD_CIPHER_NONE) {
        return AEAD_ERR_KEY_LEN;
    }
    if (in_len < 16u || (in_len % 8u) != 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    n = in_len / 8u - 1u;
    produced = n * 8u;
    writable = (out_cap < produced) ? out_cap : produced;
    if (kw_partial_overlap(in, in_len, out, writable)) {
        return AEAD_ERR_OVERLAP;
    }
    if (out_cap < produced) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }

    st = aead_key_init_ex(&key, kw_cipher(kek_len), kek, kek_len,
                          AEAD_BACKEND_AUTO);
    if (st != AEAD_OK) {
        return st;
    }
    if (padded && n == 1u) {
        uint8_t b[16];

        st = aead_aes_decrypt_block(&key, in, b);
        if (st == AEAD_OK) {
            iv = get_be64(b);
            memcpy(out, b + 8, 8u);
        }
        aead_secure_zero(b, sizeof(b));
    } else {
        st = kw_unwrap_blocks(&key, in, n, out, &iv);
    }
    aead_key_clear(&key);
    if (st != AEAD_OK) {
        aead_secure_zero(out, out_cap);
        return st;
    }

    if (!padded) {
        uint8_t want[8];
        uint8_t got[8];

        put_be64(want, KW_IV);
        put_be64(got, iv);
        if (aead_ct_memcmp(got, want, 8u) != 0) {
            aead_secure_zero(out, out_cap);
            return AEAD_ERR_AUTH_FAILED;
        }
        *out_len = produced;
        return AEAD_OK;
    }

    {
        uint32_t hi = (uint32_t)(iv >> 32);
        uint32_t mli = (uint32_t)(iv & 0xFFFFFFFFu);
        size_t len = (size_t)mli;
        uint8_t diff = 0u;
        size_t i;

        if (hi != KWP_AIV_HI || mli == 0u ||
            len > produced || (produced - len) >= 8u) {
            aead_secure_zero(out, out_cap);
            return AEAD_ERR_AUTH_FAILED;
        }
        for (i = len; i < produced; ++i) {
            diff |= out[i];
        }
        if (diff != 0u) {
            aead_secure_zero(out, out_cap);
            return AEAD_ERR_AUTH_FAILED;
        }
        *out_len = len;
        return AEAD_OK;
    }
}

aead_status aead_aes_kw_unwrap(const uint8_t *kek, size_t kek_len,
                               const uint8_t *in, size_t in_len,
                               uint8_t *out, size_t out_cap, size_t *out_len)
{
    return kw_unwrap_impl(kek, kek_len, in, in_len, out, out_cap, out_len, 0);
}

aead_status aead_aes_kwp_unwrap(const uint8_t *kek, size_t kek_len,
                                const uint8_t *in, size_t in_len,
                                uint8_t *out, size_t out_cap, size_t *out_len)
{
    return kw_unwrap_impl(kek, kek_len, in, in_len, out, out_cap, out_len, 1);
}
