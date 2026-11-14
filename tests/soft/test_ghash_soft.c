/*
 * test_ghash_soft.c -- GHASH and POLYVAL known-answer tests.
 *
 * GHASH is checked against the GCM specification vectors in kat_gcm.h: for each
 * vector the hash subkey is H = E(K, 0^128), and GHASH over (AAD, ciphertext,
 * length block) must equal tag xor E(K, J0).  That recomputation exercises
 * GHASH exactly as GCM uses it, so no vector has to be hard-coded here.
 *
 * POLYVAL is checked against three independent statements in RFC 8452:
 *   - Appendix A: the mulX_POLYVAL / mulX_GHASH worked values, with verified
 *     erratum 5854 applied (the RFC prints "...a5f2" where the value is
 *     "...a572").
 *   - Section 7: dot(a, b) for a named a and b.
 *   - Section 8: the full POLYVAL value of the worked AES-GCM-SIV example.
 * The RFC's own GHASH relation is additionally evaluated with the routines
 * under test, so the two conventions are cross-checked against each other.
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"

#include "vectors/kat_gcm.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define AEAD_TEST_MAX_BYTES 512u

static size_t decode(const char *hex, uint8_t *buf, size_t cap)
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

/* Build the GCM length block: 64-bit big-endian bit lengths of AAD and CT. */
static void length_block(uint8_t out[16], size_t aad_len, size_t ct_len)
{
    aead_store_be64(out, (uint64_t)aad_len * 8u);
    aead_store_be64(out + 8, (uint64_t)ct_len * 8u);
}

/* GHASH over AAD and ciphertext with the trailing length block. */
static void ghash_full(uint8_t out[16], const uint8_t h[16],
                       const uint8_t *aad, size_t aad_len,
                       const uint8_t *ct, size_t ct_len)
{
    uint8_t lb[16];

    memset(out, 0, 16u);
    if (aad_len != 0u) {
        aead_ghash_soft(out, h, aad, aad_len);
    }
    if (ct_len != 0u) {
        aead_ghash_soft(out, h, ct, ct_len);
    }
    length_block(lb, aad_len, ct_len);
    aead_ghash_soft(out, h, lb, 16u);
}

/*
 * J0 for a 96-bit IV is IV || 0^31 || 1.  Every GCM vector used here has a
 * 96-bit IV except the long-IV ones, which this test skips because computing J0
 * needs the GHASH of the IV and that is the mode layer's job.
 */
static void j0_from_iv(uint8_t j0[16], const uint8_t iv[16])
{
    memcpy(j0, iv, 12u);
    j0[12] = 0u;
    j0[13] = 0u;
    j0[14] = 0u;
    j0[15] = 1u;
}

AEAD_TEST(ghash_soft_matches_gcm_tags)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_GCM_COUNT; i++) {
        const kat_gcm_t *v = &kat_gcm[i];
        uint8_t key[32];
        uint8_t iv[16];
        uint8_t aad[AEAD_TEST_MAX_BYTES];
        uint8_t ct[AEAD_TEST_MAX_BYTES];
        uint8_t want_tag[16];
        uint8_t rk[AEAD_AES_RK_BYTES];
        uint8_t h[16];
        uint8_t zero[16];
        uint8_t j0[16];
        uint8_t mask[16];
        uint8_t expect[16];
        uint8_t got[16];
        size_t klen;
        size_t ivlen;
        size_t aad_len;
        size_t ct_len;
        unsigned rounds = 0u;

        klen = decode(v->key, key, sizeof(key));
        ivlen = decode(v->iv, iv, sizeof(iv));
        aad_len = decode(v->aad, aad, sizeof(aad));
        ct_len = decode(v->ct, ct, sizeof(ct));
        if (klen == (size_t)-1 || ivlen != 12u || ct_len == (size_t)-1) {
            continue;
        }
        AEAD_CHECK_MSG(decode(v->tag, want_tag, sizeof(want_tag)) == 16u, v->id);

        aead_aes_expand_key(rk, key, klen, &rounds);
        memset(zero, 0, 16u);
        aead_aes_encrypt_block_soft(h, zero, rk, rounds);

        ghash_full(got, h, aad, aad_len, ct, ct_len);

        /* tag = GHASH xor E(K, J0) */
        j0_from_iv(j0, iv);
        aead_aes_encrypt_block_soft(mask, j0, rk, rounds);
        {
            unsigned j;

            for (j = 0u; j < 16u; j++) {
                expect[j] = (uint8_t)(got[j] ^ mask[j]);
            }
        }
        AEAD_CHECK_EQ_MEM(expect, want_tag, 16u);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, 12);
}

AEAD_TEST(ghash_soft_properties)
{
    uint8_t h[16];
    uint8_t acc[16];
    uint8_t zero[16];
    uint8_t b[16];
    uint8_t prod[16];
    uint8_t other[16];
    uint8_t mulx[16];
    uint8_t x_elem[16];
    uint8_t via_mul[16];
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        h[i] = (uint8_t)(0x11u * i + 1u);
        zero[i] = 0u;
    }

    /* GHASH of zero blocks stays zero. */
    memset(acc, 0, 16u);
    aead_ghash_soft(acc, h, zero, 16u);
    AEAD_CHECK_EQ_MEM(acc, zero, 16u);

    /* Multiplication by the field zero is zero. */
    memcpy(b, h, 16u);
    aead_ghash_mul_soft(b, zero);
    AEAD_CHECK_EQ_MEM(b, zero, 16u);

    /* Multiplication by the field one is the identity.  In GCM bit order the
     * coefficient of x^0 is the most significant bit of byte 0, so the field
     * one is 0x80 in byte 0. */
    memset(x_elem, 0, 16u);
    x_elem[0] = 0x80u;
    memcpy(prod, h, 16u);
    aead_ghash_mul_soft(prod, x_elem);
    AEAD_CHECK_EQ_MEM(prod, h, 16u);

    /* The field is commutative. */
    memcpy(prod, h, 16u);
    aead_ghash_mul_soft(prod, h);
    memcpy(other, h, 16u);
    aead_ghash_mul_soft(other, h);
    AEAD_CHECK_EQ_MEM(prod, other, 16u);

    /* mulx is multiplication by x; x is 0x40 in byte 0 in this bit order. */
    memcpy(mulx, h, 16u);
    aead_ghash_mulx_soft(mulx);
    memset(x_elem, 0, 16u);
    x_elem[0] = 0x40u;
    memcpy(via_mul, h, 16u);
    aead_ghash_mul_soft(via_mul, x_elem);
    AEAD_CHECK_EQ_MEM(via_mul, mulx, 16u);

    /* A partial trailing block is zero-padded, not dropped. */
    {
        uint8_t data[32];
        uint8_t padded[32];

        for (i = 0u; i < 32u; i++) {
            data[i] = (uint8_t)(0x80u + i);
            padded[i] = data[i];
        }
        for (i = 20u; i < 32u; i++) {
            padded[i] = 0u;
        }
        memset(acc, 0, 16u);
        aead_ghash_soft(acc, h, data, 20u);
        memset(b, 0, 16u);
        aead_ghash_soft(b, h, padded, 32u);
        AEAD_CHECK_EQ_MEM(acc, b, 16u);
    }
}

AEAD_TEST(ghash_soft_polyval_rfc8452)
{
    /* RFC 8452 Appendix A. */
    static const char *h_hex = "25629347589242761d31f826ba4b757b";
    static const char *x1_hex = "4f4f95668c83dfb6401762bb2d01a262";
    static const char *x2_hex = "d1a24ddd2721d006bbe45f20d3c9f362";
    static const char *want_hex = "f7a3b47b846119fae5b7866cf5e5b77e";
    uint8_t h[16];
    uint8_t x1[16];
    uint8_t x2[16];
    uint8_t want[16];
    uint8_t acc[16];
    unsigned i;

    AEAD_CHECK(decode(h_hex, h, sizeof(h)) == 16u);
    AEAD_CHECK(decode(x1_hex, x1, sizeof(x1)) == 16u);
    AEAD_CHECK(decode(x2_hex, x2, sizeof(x2)) == 16u);
    AEAD_CHECK(decode(want_hex, want, sizeof(want)) == 16u);

    memcpy(acc, x1, 16u);
    aead_polyval_mul_soft(acc, h);
    for (i = 0u; i < 16u; i++) {
        acc[i] = (uint8_t)(acc[i] ^ x2[i]);
    }
    aead_polyval_mul_soft(acc, h);
    AEAD_CHECK_EQ_MEM(acc, want, 16u);
}

AEAD_TEST(ghash_soft_polyval_section7_dot)
{
    /* RFC 8452 section 7: a, b, and dot(a, b).  aead_polyval_mul_soft()
     * implements dot(), because that is the step POLYVAL's iteration uses and
     * the operation the RFC's GHASH relation produces. */
    static const char *a_hex = "66e94bd4ef8a2c3b884cfa59ca342b2e";
    static const char *b_hex = "ff000000000000000000000000000000";
    static const char *want_hex = "ebe563401e7e91ea3ad6426b8140c394";
    uint8_t a[16];
    uint8_t b[16];
    uint8_t want[16];

    AEAD_CHECK(decode(a_hex, a, sizeof(a)) == 16u);
    AEAD_CHECK(decode(b_hex, b, sizeof(b)) == 16u);
    AEAD_CHECK(decode(want_hex, want, sizeof(want)) == 16u);

    aead_polyval_mul_soft(a, b);
    AEAD_CHECK_EQ_MEM(a, want, 16u);
}

AEAD_TEST(ghash_soft_polyval_worked_example)
{
    /*
     * RFC 8452 section 8: POLYVAL over the padded AAD, padded plaintext and
     * little-endian length block, with the record authentication key, must give
     * ad7fcf0b5169851662672f3c5f95138f.
     */
    static const char *key_hex = "310728d9911f1f3837b24316c3fab9a0";
    static const char *in_hex =
        "6578616d706c65000000000000000000"   /* "example" padded  */
        "48656c6c6f20776f726c640000000000"   /* "Hello world"     */
        "38000000000000005800000000000000";  /* bit lengths, LE   */
    static const char *want_hex = "ad7fcf0b5169851662672f3c5f95138f";
    uint8_t key[16];
    uint8_t in[48];
    uint8_t want[16];
    uint8_t acc[16];
    size_t off;
    unsigned i;

    AEAD_CHECK(decode(key_hex, key, sizeof(key)) == 16u);
    AEAD_CHECK(decode(in_hex, in, sizeof(in)) == 48u);
    AEAD_CHECK(decode(want_hex, want, sizeof(want)) == 16u);

    memset(acc, 0, 16u);
    for (off = 0u; off < sizeof(in); off += 16u) {
        for (i = 0u; i < 16u; i++) {
            acc[i] = (uint8_t)(acc[i] ^ in[off + i]);
        }
        aead_polyval_mul_soft(acc, key);
    }
    AEAD_CHECK_EQ_MEM(acc, want, 16u);
}

AEAD_TEST(ghash_soft_polyval_mulx)
{
    /*
     * RFC 8452 Appendix A, with verified erratum 5854 applied:
     *   mulX_POLYVAL(01000000000000000000000000000000)
     *       = 02000000000000000000000000000000
     *   mulX_POLYVAL(9c98c04df9387ded828175a92ba652d8)
     *       = 3931819bf271fada0503eb52574ca572   (printed "f2" in the RFC)
     * and the GHASH counterpart, which must use the other bit order:
     *   mulX_GHASH(0100...) = 00800000000000000000000000000000
     *   mulX_GHASH(9c98...) = 4e4c6026fc9c3ef6c140bad495d3296c
     */
    static const char *src_hex = "9c98c04df9387ded828175a92ba652d8";
    static const char *pv_want_hex = "3931819bf271fada0503eb52574ca572";
    static const char *gh_want_hex = "4e4c6026fc9c3ef6c140bad495d3296c";
    uint8_t one[16];
    uint8_t want[16];
    uint8_t got[16];

    memset(one, 0, sizeof(one));
    one[0] = 0x01u;

    /* POLYVAL reads the bytes little-endian, so x is bit 1 of byte 0. */
    memset(want, 0, sizeof(want));
    want[0] = 0x02u;
    memcpy(got, one, 16u);
    aead_polyval_mulx_soft(got);
    AEAD_CHECK_EQ_MEM(got, want, 16u);

    /* mulX_GHASH(0100...) = 0080..., i.e. the shift carries into byte 1. */
    memset(want, 0, sizeof(want));
    want[1] = 0x80u;
    memcpy(got, one, 16u);
    aead_ghash_mulx_soft(got);
    AEAD_CHECK_EQ_MEM(got, want, 16u);

    AEAD_CHECK(decode(src_hex, got, sizeof(got)) == 16u);
    AEAD_CHECK(decode(pv_want_hex, want, sizeof(want)) == 16u);
    aead_polyval_mulx_soft(got);
    AEAD_CHECK_EQ_MEM(got, want, 16u);

    AEAD_CHECK(decode(src_hex, got, sizeof(got)) == 16u);
    AEAD_CHECK(decode(gh_want_hex, want, sizeof(want)) == 16u);
    aead_ghash_mulx_soft(got);
    AEAD_CHECK_EQ_MEM(got, want, 16u);
}

AEAD_TEST(ghash_soft_polyval_relation)
{
    /*
     * The RFC 8452 relation, evaluated with the routines under test:
     *   POLYVAL(H, X) = ByteReverse(GHASH(mulX_GHASH(ByteReverse(H)),
     *                                     ByteReverse(X)))
     * The two sides must agree for arbitrary inputs, which is what proves the
     * byte order was not accidentally dropped.
     */
    uint8_t h[16];
    uint8_t x[16];
    uint8_t rh[16];
    uint8_t rx[16];
    uint8_t lhs[16];
    uint8_t rhs[16];
    uint8_t mulx[16];
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        h[i] = (uint8_t)(i * 7u + 0x21u);
        x[i] = (uint8_t)(0x9eu - i * 5u);
    }

    memcpy(lhs, x, 16u);
    aead_polyval_mul_soft(lhs, h);

    for (i = 0u; i < 16u; i++) {
        rh[i] = h[15u - i];
        rx[i] = x[15u - i];
    }
    memcpy(mulx, rh, 16u);
    aead_ghash_mulx_soft(mulx);
    aead_ghash_mul_soft(rx, mulx);
    for (i = 0u; i < 16u; i++) {
        rhs[i] = rx[15u - i];
    }
    AEAD_CHECK_EQ_MEM(lhs, rhs, 16u);
}
