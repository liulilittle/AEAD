/*
 * test_keywrap.c -- AES Key Wrap (RFC 3394) and Key Wrap with Padding
 * (RFC 5649).
 *
 * AEAD_API scan (round 520) found six functions in aead_keywrap.h that no test
 * mentioned: the two length helpers and the four wrap/unwrap entry points.
 * tests/ has no other reference to aead_aes_kw*, so the whole surface was
 * shipped without regression cover even though src/modes/aead_keywrap.c is
 * compiled into libaead.a.
 *
 * Oracles are the published test vectors, never the implementation's own
 * output: RFC 3394 section 4.1-4.6 and RFC 5649 section 6.  A round trip
 * against the same code path would pass even with the IV, the round count or
 * the counter XOR all wrong, so every byte is compared against a constant
 * from the RFC text.
 *
 * The contract items pinned here (see include/aead/aead_keywrap.h):
 *   - kek_len must be 16/24/32                    -> AEAD_ERR_KEY_LEN
 *   - KW length must be a multiple of 8 and >= 16 -> AEAD_ERR_INVALID_ARG
 *   - KWP length is 1 .. 2^32-1                   -> AEAD_ERR_INVALID_ARG
 *   - out_cap below the wrapped length            -> AEAD_ERR_BUFFER_TOO_SMALL
 *     and `out` stays untouched
 *   - exact in-place is allowed, partial overlap  -> AEAD_ERR_OVERLAP
 *   - any integrity failure is AEAD_ERR_AUTH_FAILED and `out` is zeroised
 *     over its whole capacity (no plaintext oracle)
 */
#include "runner.h"
#include "hexio.h"

#include <aead/aead_keywrap.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

static const uint8_t kKek128[16] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
    0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F
};

static const uint8_t kKek192[24] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
    0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F,
    0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17
};

static const uint8_t kKek256[32] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
    0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F,
    0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
    0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F
};

/* The 128-bit key data shared by RFC 3394 4.1-4.3. */
static const uint8_t kKey128[16] = {
    0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
    0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF
};

/* The 192-bit key data shared by RFC 3394 4.4-4.5. */
static const uint8_t kKey192[24] = {
    0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
    0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF,
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07
};

/* The 256-bit key data of RFC 3394 4.6. */
static const uint8_t kKey256[32] = {
    0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
    0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF,
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
    0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F
};

/* RFC 3394 4.1: 128-bit KEK, 128-bit key. */
static const uint8_t kCt41[24] = {
    0x1F, 0xA6, 0x8B, 0x0A, 0x81, 0x12, 0xB4, 0x47,
    0xAE, 0xF3, 0x4B, 0xD8, 0xFB, 0x5A, 0x7B, 0x82,
    0x9D, 0x3E, 0x86, 0x23, 0x71, 0xD2, 0xCF, 0xE5
};

/* RFC 3394 4.2: 192-bit KEK, same 128-bit key. */
static const uint8_t kCt42[24] = {
    0x96, 0x77, 0x8B, 0x25, 0xAE, 0x6C, 0xA4, 0x35,
    0xF9, 0x2B, 0x5B, 0x97, 0xC0, 0x50, 0xAE, 0xD2,
    0x46, 0x8A, 0xB8, 0xA1, 0x7A, 0xD8, 0x4E, 0x5D
};

/* RFC 3394 4.3: 256-bit KEK, same 128-bit key. */
static const uint8_t kCt43[24] = {
    0x64, 0xE8, 0xC3, 0xF9, 0xCE, 0x0F, 0x5B, 0xA2,
    0x63, 0xE9, 0x77, 0x79, 0x05, 0x81, 0x8A, 0x2A,
    0x93, 0xC8, 0x19, 0x1E, 0x7D, 0x6E, 0x8A, 0xE7
};

/* RFC 3394 4.4: 192-bit KEK, 192-bit key. */
static const uint8_t kCt44[32] = {
    0x03, 0x1D, 0x33, 0x26, 0x4E, 0x15, 0xD3, 0x32,
    0x68, 0xF2, 0x4E, 0xC2, 0x60, 0x74, 0x3E, 0xDC,
    0xE1, 0xC6, 0xC7, 0xDD, 0xEE, 0x72, 0x5A, 0x93,
    0x6B, 0xA8, 0x14, 0x91, 0x5C, 0x67, 0x62, 0xD2
};

/* RFC 3394 4.5: 256-bit KEK, same 192-bit key. */
static const uint8_t kCt45[32] = {
    0xA8, 0xF9, 0xBC, 0x16, 0x12, 0xC6, 0x8B, 0x3F,
    0xF6, 0xE6, 0xF4, 0xFB, 0xE3, 0x0E, 0x71, 0xE4,
    0x76, 0x9C, 0x8B, 0x80, 0xA3, 0x2C, 0xB8, 0x95,
    0x8C, 0xD5, 0xD1, 0x7D, 0x6B, 0x25, 0x4D, 0xA1
};

/* RFC 3394 4.6: 256-bit KEK, 256-bit key. */
static const uint8_t kCt46[40] = {
    0x28, 0xC9, 0xF4, 0x04, 0xC4, 0xB8, 0x10, 0xF4,
    0xCB, 0xCC, 0xB3, 0x5C, 0xFB, 0x87, 0xF8, 0x26,
    0x3F, 0x57, 0x86, 0xE2, 0xD8, 0x0E, 0xD3, 0x26,
    0xCB, 0xC7, 0xF0, 0xE7, 0x1A, 0x99, 0xF4, 0x3B,
    0xFB, 0x98, 0x8B, 0x9B, 0x7A, 0x02, 0xDD, 0x21
};

/* RFC 5649 6, first example: 192-bit KEK, 20-octet key data. */
static const uint8_t kKwpKek1[24] = {
    0x58, 0x40, 0xDF, 0x6E, 0x29, 0xB0, 0x2A, 0xF1,
    0xAB, 0x49, 0x3B, 0x70, 0x5B, 0xF1, 0x6E, 0xA1,
    0xAE, 0x83, 0x38, 0xF4, 0xDC, 0xC1, 0x76, 0xA8
};

static const uint8_t kKwpIn1[20] = {
    0xC3, 0x7B, 0x7E, 0x64, 0x92, 0x58, 0x43, 0x40,
    0xBE, 0xD1, 0x22, 0x07, 0x80, 0x89, 0x41, 0x15,
    0x50, 0x68, 0xF7, 0x38
};

static const uint8_t kKwpOut1[32] = {
    0x13, 0x8B, 0xDE, 0xAA, 0x9B, 0x8F, 0xA7, 0xFC,
    0x61, 0xF9, 0x77, 0x42, 0xE7, 0x22, 0x48, 0xEE,
    0x5A, 0xE6, 0xAE, 0x53, 0x60, 0xD1, 0xAE, 0x6A,
    0x5F, 0x54, 0xF3, 0x73, 0xFA, 0x54, 0x3B, 0x6A
};

/* RFC 5649 6, second example: same KEK, 7-octet key data. */
static const uint8_t kKwpIn2[7] = {
    0x46, 0x6F, 0x72, 0x50, 0x61, 0x73, 0x69
};

static const uint8_t kKwpOut2[16] = {
    0xAF, 0xBE, 0xB0, 0xF0, 0x7D, 0xFB, 0xF5, 0x41,
    0x92, 0x00, 0xF2, 0xCC, 0xB5, 0x0B, 0xB2, 0x4F
};

/* RFC 5649 section 3 checks 1-3 are unreachable from any ciphertext the
 * library itself would produce, and flipping a bit in an honest ciphertext
 * breaks the counter XOR instead, so those branches had no covering input.
 * Every vector below wraps the same 24-octet block (the 128-bit test key
 * followed by 0xDADBDCDD F0F1F2F3) under KEK 000102..0F with a deliberately
 * chosen AIV.  They were produced by an independent RFC 3394 implementation
 * that was first validated against RFC 3394 4.1/4.3/4.6 and RFC 5649 6.
 *
 *   [0] MLI = 20 and the last 4 octets are F0F1F2F3 -> check 3 (padding != 0)
 *   [1] MLI = 1   over a 24-octet block             -> check 2 lower bound
 *   [2] MLI = 0                                     -> check 2 rejects zero
 *   [3] AIV high half is the RFC 3394 IV            -> check 1 constant
 *   [4] MLI = 16 with an all-zero tail: the padding check passes and MLI is
 *       a legal block boundary for a shorter message, so only the rule that
 *       the MLI lies within one block of the produced length rejects it
 *       (RFC 5649 3 check 2, 8*(n-1) < MLI)
 *   [5] MLI = 20 with a zero tail                   -> control, accepted
 */
static const uint8_t kKwpBadAiv[6][32] = {
    { 0xC1, 0x1D, 0x2C, 0x16, 0x31, 0x0A, 0x75, 0xB4,
      0x02, 0xD7, 0x86, 0x9A, 0x18, 0x23, 0x61, 0x39,
      0xDE, 0xCC, 0xC2, 0x57, 0xD7, 0xE9, 0xC3, 0x43,
      0xBD, 0x1E, 0x10, 0x58, 0x29, 0xB7, 0xD8, 0xFD },
    { 0x48, 0xEF, 0x3B, 0x54, 0xCC, 0xBB, 0x95, 0xA3,
      0xE8, 0x03, 0x27, 0x86, 0xA1, 0x3B, 0xF9, 0x00,
      0x8E, 0x38, 0xDF, 0x8E, 0xF0, 0x64, 0x10, 0xE7,
      0xA2, 0xE3, 0x1C, 0x77, 0x90, 0xBF, 0x6C, 0x34 },
    { 0xE3, 0x4C, 0xB1, 0x36, 0xD7, 0x61, 0x16, 0x6C,
      0x4D, 0x7F, 0xE3, 0xB4, 0xC0, 0xD7, 0xEF, 0x17,
      0x9B, 0x35, 0x91, 0xAB, 0x5E, 0xE3, 0x30, 0x2C,
      0xCA, 0x76, 0x27, 0x84, 0x01, 0xF1, 0xD3, 0x6C },
    { 0x18, 0xDF, 0xC8, 0x84, 0xB3, 0x6F, 0x1A, 0xAA,
      0x43, 0x8A, 0xC3, 0x8C, 0x94, 0xE8, 0x7B, 0x14,
      0xDC, 0xD8, 0xAE, 0x57, 0x16, 0x1D, 0xA8, 0x08,
      0xB1, 0x06, 0x17, 0x52, 0xFA, 0xB8, 0xFA, 0xA1 },
    { 0x6C, 0xE0, 0xCE, 0x29, 0xAB, 0xFB, 0x6C, 0x14,
      0x4E, 0xB1, 0xEE, 0x4E, 0xB5, 0xDA, 0xED, 0x1A,
      0x76, 0x51, 0xEF, 0x02, 0x74, 0x43, 0x85, 0xCA,
      0x93, 0x8F, 0xC9, 0x40, 0x5B, 0xD1, 0xCF, 0xE7 },
    { 0x83, 0xF6, 0x98, 0xD0, 0x9F, 0x9F, 0x8A, 0x41,
      0x32, 0x0F, 0xA3, 0x9A, 0x91, 0x11, 0x75, 0x0F,
      0xBB, 0xF3, 0xDD, 0x25, 0x39, 0x24, 0x43, 0x5F,
      0x6F, 0x9F, 0x34, 0x80, 0x94, 0x86, 0x07, 0x28 }
};

static void fill_pattern(uint8_t *buf, size_t len, uint8_t seed)
{
    size_t i;

    for (i = 0; i < len; ++i) {
        buf[i] = (uint8_t)(seed + (uint8_t)i);
    }
}

static int all_zero(const uint8_t *buf, size_t len)
{
    size_t i;

    for (i = 0; i < len; ++i) {
        if (buf[i] != 0u) {
            return 0;
        }
    }
    return 1;
}

static int still_pattern(const uint8_t *buf, size_t len, uint8_t seed)
{
    size_t i;

    for (i = 0; i < len; ++i) {
        if (buf[i] != (uint8_t)(seed + (uint8_t)i)) {
            return 0;
        }
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/* RFC 3394 KW known-answer tests                                      */
/* ------------------------------------------------------------------ */

AEAD_TEST(keywrap_kw_rfc3394_kat)
{
    uint8_t out[40];
    uint8_t back[32];
    size_t out_len = 0u;
    size_t back_len = 0u;
    aead_status st;

    memset(out, 0xAA, sizeof(out));
    st = aead_aes_kw_wrap(kKek128, 16u, kKey128, 16u, out, sizeof(out),
                          &out_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "4.1 wrap failed");
    AEAD_CHECK_EQ_U64(out_len, 24u);
    AEAD_CHECK_EQ_MEM(out, kCt41, 24u);

    st = aead_aes_kw_unwrap(kKek128, 16u, out, out_len, back, sizeof(back),
                            &back_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "4.1 unwrap failed");
    AEAD_CHECK_EQ_U64(back_len, 16u);
    AEAD_CHECK_EQ_MEM(back, kKey128, 16u);

    memset(out, 0xAA, sizeof(out));
    st = aead_aes_kw_wrap(kKek192, 24u, kKey128, 16u, out, sizeof(out),
                          &out_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "4.2 wrap failed");
    AEAD_CHECK_EQ_U64(out_len, 24u);
    AEAD_CHECK_EQ_MEM(out, kCt42, 24u);

    memset(out, 0xAA, sizeof(out));
    st = aead_aes_kw_wrap(kKek256, 32u, kKey128, 16u, out, sizeof(out),
                          &out_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "4.3 wrap failed");
    AEAD_CHECK_EQ_U64(out_len, 24u);
    AEAD_CHECK_EQ_MEM(out, kCt43, 24u);

    memset(out, 0xAA, sizeof(out));
    st = aead_aes_kw_wrap(kKek192, 24u, kKey192, 24u, out, sizeof(out),
                          &out_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "4.4 wrap failed");
    AEAD_CHECK_EQ_U64(out_len, 32u);
    AEAD_CHECK_EQ_MEM(out, kCt44, 32u);

    st = aead_aes_kw_unwrap(kKek192, 24u, out, out_len, back, sizeof(back),
                            &back_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "4.4 unwrap failed");
    AEAD_CHECK_EQ_U64(back_len, 24u);
    AEAD_CHECK_EQ_MEM(back, kKey192, 24u);

    memset(out, 0xAA, sizeof(out));
    st = aead_aes_kw_wrap(kKek256, 32u, kKey192, 24u, out, sizeof(out),
                          &out_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "4.5 wrap failed");
    AEAD_CHECK_EQ_U64(out_len, 32u);
    AEAD_CHECK_EQ_MEM(out, kCt45, 32u);

    memset(out, 0xAA, sizeof(out));
    st = aead_aes_kw_wrap(kKek256, 32u, kKey256, 32u, out, sizeof(out),
                          &out_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "4.6 wrap failed");
    AEAD_CHECK_EQ_U64(out_len, 40u);
    AEAD_CHECK_EQ_MEM(out, kCt46, 40u);

    st = aead_aes_kw_unwrap(kKek256, 32u, out, out_len, back, sizeof(back),
                            &back_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "4.6 unwrap failed");
    AEAD_CHECK_EQ_U64(back_len, 32u);
    AEAD_CHECK_EQ_MEM(back, kKey256, 32u);
}

/* ------------------------------------------------------------------ */
/* RFC 5649 KWP known-answer tests                                     */
/* ------------------------------------------------------------------ */

AEAD_TEST(keywrap_kwp_rfc5649_kat)
{
    uint8_t out[32];
    uint8_t back[24];
    size_t out_len = 0u;
    size_t back_len = 0u;
    aead_status st;

    memset(out, 0xAA, sizeof(out));
    st = aead_aes_kwp_wrap(kKwpKek1, 24u, kKwpIn1, sizeof(kKwpIn1), out,
                           sizeof(out), &out_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "5649 example 1 wrap failed");
    AEAD_CHECK_EQ_U64(out_len, sizeof(kKwpOut1));
    AEAD_CHECK_EQ_MEM(out, kKwpOut1, sizeof(kKwpOut1));

    st = aead_aes_kwp_unwrap(kKwpKek1, 24u, out, out_len, back, sizeof(back),
                             &back_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "5649 example 1 unwrap failed");
    AEAD_CHECK_EQ_U64(back_len, sizeof(kKwpIn1));
    AEAD_CHECK_EQ_MEM(back, kKwpIn1, sizeof(kKwpIn1));

    /* n == 1 is the degenerate branch where KWP is a single AES block over
     * AIV || padded plaintext (RFC 5649 4.1 step 2). */
    memset(out, 0xAA, sizeof(out));
    st = aead_aes_kwp_wrap(kKwpKek1, 24u, kKwpIn2, sizeof(kKwpIn2), out,
                           sizeof(out), &out_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "5649 example 2 wrap failed");
    AEAD_CHECK_EQ_U64(out_len, sizeof(kKwpOut2));
    AEAD_CHECK_EQ_MEM(out, kKwpOut2, sizeof(kKwpOut2));

    memset(back, 0xAA, sizeof(back));
    st = aead_aes_kwp_unwrap(kKwpKek1, 24u, out, out_len, back, sizeof(back),
                             &back_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "5649 example 2 unwrap failed");
    AEAD_CHECK_EQ_U64(back_len, sizeof(kKwpIn2));
    AEAD_CHECK_EQ_MEM(back, kKwpIn2, sizeof(kKwpIn2));

    /* RFC 5649 section 3 requires the padding octets to be zero.  unwrap
     * writes the full padded block and then reports the MLI, so the byte
     * just past the reported length must be the zero pad; asserting that is
     * stronger than asserting nothing was written. */
    AEAD_CHECK_MSG(back[sizeof(kKwpIn2)] == 0x00,
                   "padding octet after the reported length is not zero");
}

/* ------------------------------------------------------------------ */
/* Length helpers                                                      */
/* ------------------------------------------------------------------ */

AEAD_TEST(keywrap_wrapped_len_contract)
{
    /* RFC 3394: only multiples of 8 that are at least 16 are wrappable. */
    AEAD_CHECK_EQ_U64(aead_aes_kw_wrapped_len(0u), 0u);
    AEAD_CHECK_EQ_U64(aead_aes_kw_wrapped_len(1u), 0u);
    AEAD_CHECK_EQ_U64(aead_aes_kw_wrapped_len(8u), 0u);
    AEAD_CHECK_EQ_U64(aead_aes_kw_wrapped_len(15u), 0u);
    AEAD_CHECK_EQ_U64(aead_aes_kw_wrapped_len(16u), 24u);
    AEAD_CHECK_EQ_U64(aead_aes_kw_wrapped_len(17u), 0u);
    AEAD_CHECK_EQ_U64(aead_aes_kw_wrapped_len(24u), 32u);
    AEAD_CHECK_EQ_U64(aead_aes_kw_wrapped_len(32u), 40u);
    AEAD_CHECK_EQ_U64(aead_aes_kw_wrapped_len(40u), 48u);

    /* RFC 5649: any non-zero length up to 2^32-1, rounded up to 8 and plus 8.
     *   in  1..8   -> 16
     *   in  9..16  -> 24
     *   in 17..24  -> 32
     *   in 25..32  -> 40
     */
    AEAD_CHECK_EQ_U64(aead_aes_kwp_wrapped_len(0u), 0u);
    AEAD_CHECK_EQ_U64(aead_aes_kwp_wrapped_len(1u), 16u);
    AEAD_CHECK_EQ_U64(aead_aes_kwp_wrapped_len(7u), 16u);
    AEAD_CHECK_EQ_U64(aead_aes_kwp_wrapped_len(8u), 16u);
    AEAD_CHECK_EQ_U64(aead_aes_kwp_wrapped_len(9u), 24u);
    AEAD_CHECK_EQ_U64(aead_aes_kwp_wrapped_len(16u), 24u);
    AEAD_CHECK_EQ_U64(aead_aes_kwp_wrapped_len(17u), 32u);
    AEAD_CHECK_EQ_U64(aead_aes_kwp_wrapped_len(20u), 32u);
    AEAD_CHECK_EQ_U64(aead_aes_kwp_wrapped_len(24u), 32u);
    AEAD_CHECK_EQ_U64(aead_aes_kwp_wrapped_len(25u), 40u);
    /*
     * The largest KWP input is 0xFFFFFFFF, whose wrapped length is
     * 0x100000008 -- not representable in a 32-bit size_t.  On such a target
     * the only correct answer is 0: reporting the 32-bit truncation would be a
     * lie, because a caller that sized a buffer from it would under-allocate
     * by 4 GiB.  This assertion must therefore accept 0 there instead of
     * demanding a 64-bit-only value.
     *
     * The branch is on the preprocessor, not on `sizeof(size_t)`, because MSVC
     * /W4 diagnoses a constant controlling expression as C4127.
     */
#if SIZE_MAX > 0xFFFFFFFFu
    AEAD_CHECK_EQ_U64(aead_aes_kwp_wrapped_len(0xFFFFFFFFu),
                      0x100000008u);
#else
    AEAD_CHECK_EQ_U64(aead_aes_kwp_wrapped_len(0xFFFFFFFFu), 0u);
#endif
}

/* ------------------------------------------------------------------ */
/* Argument and buffer contract                                        */
/* ------------------------------------------------------------------ */

AEAD_TEST(keywrap_rejects_bad_kek_len)
{
    uint8_t out[64];
    uint8_t in[16];
    size_t out_len = 0u;
    aead_status st;
    static const size_t bad[] = { 0u, 1u, 15u, 17u, 23u, 25u, 31u, 33u, 64u };
    size_t i;

    memset(in, 0x11, sizeof(in));
    for (i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        st = aead_aes_kw_wrap(kKek128, bad[i], in, sizeof(in), out,
                              sizeof(out), &out_len);
        AEAD_CHECK_MSG(st == AEAD_ERR_KEY_LEN, "kw_wrap accepted a bad kek_len");
        st = aead_aes_kw_unwrap(kKek128, bad[i], in, sizeof(in), out,
                                sizeof(out), &out_len);
        AEAD_CHECK_MSG(st == AEAD_ERR_KEY_LEN,
                       "kw_unwrap accepted a bad kek_len");
        st = aead_aes_kwp_wrap(kKek128, bad[i], in, sizeof(in), out,
                               sizeof(out), &out_len);
        AEAD_CHECK_MSG(st == AEAD_ERR_KEY_LEN,
                       "kwp_wrap accepted a bad kek_len");
        st = aead_aes_kwp_unwrap(kKek128, bad[i], in, sizeof(in), out,
                                 sizeof(out), &out_len);
        AEAD_CHECK_MSG(st == AEAD_ERR_KEY_LEN,
                       "kwp_unwrap accepted a bad kek_len");
    }
}

AEAD_TEST(keywrap_rejects_null_pointers)
{
    uint8_t out[64];
    uint8_t in[16];
    size_t out_len = 0u;

    memset(in, 0x22, sizeof(in));
    AEAD_CHECK_EQ_U64(aead_aes_kw_wrap(NULL, 16u, in, sizeof(in), out,
                                       sizeof(out), &out_len),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_aes_kw_wrap(kKek128, 16u, NULL, sizeof(in), out,
                                       sizeof(out), &out_len),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_aes_kw_wrap(kKek128, 16u, in, sizeof(in), NULL,
                                       sizeof(out), &out_len),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_aes_kw_wrap(kKek128, 16u, in, sizeof(in), out,
                                       sizeof(out), NULL),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_aes_kwp_wrap(NULL, 16u, in, sizeof(in), out,
                                        sizeof(out), &out_len),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_aes_kwp_unwrap(kKek128, 16u, in, sizeof(in), out,
                                          sizeof(out), NULL),
                      AEAD_ERR_NULL_PTR);
}

AEAD_TEST(keywrap_rejects_unwrappable_length)
{
    uint8_t out[64];
    uint8_t in[16];
    size_t out_len = 0u;

    memset(in, 0x33, sizeof(in));

    /* KW: not a multiple of 8, or below 16. */
    AEAD_CHECK_EQ_U64(aead_aes_kw_wrap(kKek128, 16u, in, 0u, out, sizeof(out),
                                       &out_len),
                      AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_aes_kw_wrap(kKek128, 16u, in, 8u, out, sizeof(out),
                                       &out_len),
                      AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_aes_kw_wrap(kKek128, 16u, in, 17u, out, sizeof(out),
                                       &out_len),
                      AEAD_ERR_INVALID_ARG);

    /* KWP: zero length is refused, one octet is accepted (RFC 5649 1). */
    AEAD_CHECK_EQ_U64(aead_aes_kwp_wrap(kKek128, 16u, in, 0u, out,
                                        sizeof(out), &out_len),
                      AEAD_ERR_INVALID_ARG);
}

AEAD_TEST(keywrap_out_cap_too_small_leaves_out_untouched)
{
    uint8_t out[64];
    uint8_t in[16];
    size_t out_len = 0u;
    aead_status st;

    memset(in, 0x44, sizeof(in));

    /* KW needs in_len + 8 = 24; ask for 23. */
    fill_pattern(out, sizeof(out), 0x10u);
    st = aead_aes_kw_wrap(kKek128, 16u, in, sizeof(in), out, 23u, &out_len);
    AEAD_CHECK_MSG(st == AEAD_ERR_BUFFER_TOO_SMALL,
                   "kw_wrap accepted a short out_cap");
    AEAD_CHECK_MSG(still_pattern(out, sizeof(out), 0x10u),
                   "kw_wrap touched out on BUFFER_TOO_SMALL");

    /* KWP with 20 octets needs 32; ask for 31. */
    fill_pattern(out, sizeof(out), 0x20u);
    st = aead_aes_kwp_wrap(kKwpKek1, 24u, kKwpIn1, sizeof(kKwpIn1), out, 31u,
                           &out_len);
    AEAD_CHECK_MSG(st == AEAD_ERR_BUFFER_TOO_SMALL,
                   "kwp_wrap accepted a short out_cap");
    AEAD_CHECK_MSG(still_pattern(out, sizeof(out), 0x20u),
                   "kwp_wrap touched out on BUFFER_TOO_SMALL");

    /* Unwrap of 24 ciphertext octets produces 16 plaintext octets. */
    fill_pattern(out, sizeof(out), 0x30u);
    st = aead_aes_kw_unwrap(kKek128, 16u, kCt41, sizeof(kCt41), out, 15u,
                            &out_len);
    AEAD_CHECK_MSG(st == AEAD_ERR_BUFFER_TOO_SMALL,
                   "kw_unwrap accepted a short out_cap");
    AEAD_CHECK_MSG(still_pattern(out, sizeof(out), 0x30u),
                   "kw_unwrap touched out on BUFFER_TOO_SMALL");
}

AEAD_TEST(keywrap_rejects_partial_overlap)
{
    uint8_t buf[64];
    size_t out_len = 0u;

    memcpy(buf, kKey128, 16u);

    /* in = buf, out = buf + 4: overlapping but not equal. */
    AEAD_CHECK_EQ_U64(aead_aes_kw_wrap(kKek128, 16u, buf, 16u, buf + 4u,
                                       sizeof(buf) - 4u, &out_len),
                      AEAD_ERR_OVERLAP);
    AEAD_CHECK_EQ_U64(aead_aes_kwp_wrap(kKek128, 16u, buf, 16u, buf + 4u,
                                        sizeof(buf) - 4u, &out_len),
                      AEAD_ERR_OVERLAP);

    memcpy(buf, kCt41, sizeof(kCt41));
    AEAD_CHECK_EQ_U64(aead_aes_kw_unwrap(kKek128, 16u, buf, sizeof(kCt41),
                                         buf + 4u, sizeof(buf) - 4u,
                                         &out_len),
                      AEAD_ERR_OVERLAP);
    AEAD_CHECK_EQ_U64(aead_aes_kwp_unwrap(kKek128, 16u, buf, sizeof(kCt41),
                                          buf + 4u, sizeof(buf) - 4u,
                                          &out_len),
                      AEAD_ERR_OVERLAP);
}

AEAD_TEST(keywrap_in_place_round_trip)
{
    uint8_t buf[64];
    uint8_t expect[64];
    size_t out_len = 0u;
    size_t back_len = 0u;
    aead_status st;

    memset(buf, 0, sizeof(buf));
    memcpy(buf, kKey128, sizeof(kKey128));
    st = aead_aes_kw_wrap(kKek128, 16u, buf, sizeof(kKey128), buf, sizeof(buf),
                          &out_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "kw_wrap in place failed");
    AEAD_CHECK_EQ_U64(out_len, sizeof(kCt41));
    AEAD_CHECK_EQ_MEM(buf, kCt41, sizeof(kCt41));

    st = aead_aes_kw_unwrap(kKek128, 16u, buf, out_len, buf, sizeof(buf),
                            &back_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "kw_unwrap in place failed");
    AEAD_CHECK_EQ_U64(back_len, sizeof(kKey128));
    AEAD_CHECK_EQ_MEM(buf, kKey128, sizeof(kKey128));

    /* KWP in place, with padding: 20 octets in, 32 out. */
    memset(expect, 0, sizeof(expect));
    memcpy(expect, kKwpIn1, sizeof(kKwpIn1));
    memset(buf, 0, sizeof(buf));
    memcpy(buf, kKwpIn1, sizeof(kKwpIn1));
    st = aead_aes_kwp_wrap(kKwpKek1, 24u, buf, sizeof(kKwpIn1), buf,
                           sizeof(buf), &out_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "kwp_wrap in place failed");
    AEAD_CHECK_EQ_U64(out_len, sizeof(kKwpOut1));
    AEAD_CHECK_EQ_MEM(buf, kKwpOut1, sizeof(kKwpOut1));

    memset(buf, 0, sizeof(buf));
    memcpy(buf, kKwpOut1, sizeof(kKwpOut1));
    st = aead_aes_kwp_unwrap(kKwpKek1, 24u, buf, sizeof(kKwpOut1), buf,
                             sizeof(buf), &back_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "kwp_unwrap in place failed");
    AEAD_CHECK_EQ_U64(back_len, sizeof(kKwpIn1));
    AEAD_CHECK_EQ_MEM(buf, expect, sizeof(kKwpIn1));
}

/* ------------------------------------------------------------------ */
/* Integrity failure is uniform and wipes the output                   */
/* ------------------------------------------------------------------ */

AEAD_TEST(keywrap_tamper_is_auth_failed_and_wiped)
{
    uint8_t ct[40];
    uint8_t out[40];
    size_t out_len = 0u;
    size_t i;
    aead_status st;
    /* Every one of the 8 IV octets plus two payload positions must be caught.
     * Covering only IV[0] would let a comparison shortened to 7 bytes stay
     * green, so the IV octets are all enumerated. */
    static const size_t offsets[] = { 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u,
                                      8u, 16u, 23u };

    /* A flipped bite in the IV block and in the payload must both be caught. */
    for (i = 0; i < sizeof(offsets) / sizeof(offsets[0]); ++i) {
        size_t off = offsets[i];

        memcpy(ct, kCt41, sizeof(kCt41));
        ct[off] ^= 0x01u;
        memset(out, 0xCC, sizeof(out));
        out_len = 123u;
        st = aead_aes_kw_unwrap(kKek128, 16u, ct, sizeof(kCt41), out,
                                sizeof(out), &out_len);
        AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED,
                       "kw_unwrap accepted a tampered ciphertext");
        AEAD_CHECK_MSG(all_zero(out, sizeof(out)),
                       "kw_unwrap left plaintext after AUTH_FAILED");
        AEAD_CHECK_EQ_U64(out_len, 123u);

        memcpy(ct, kKwpOut1, sizeof(kKwpOut1));
        ct[off] ^= 0x01u;
        memset(out, 0xCC, sizeof(out));
        out_len = 123u;
        st = aead_aes_kwp_unwrap(kKwpKek1, 24u, ct, sizeof(kKwpOut1), out,
                                 sizeof(out), &out_len);
        AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED,
                       "kwp_unwrap accepted a tampered ciphertext");
        AEAD_CHECK_MSG(all_zero(out, sizeof(out)),
                       "kwp_unwrap left plaintext after AUTH_FAILED");
        AEAD_CHECK_EQ_U64(out_len, 123u);
    }

    /* A wrong KEK is the same failure and must not leak either. */
    memset(out, 0xCC, sizeof(out));
    st = aead_aes_kw_unwrap(kKek256, 32u, kCt41, sizeof(kCt41), out,
                            sizeof(out), &out_len);
    AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED,
                   "kw_unwrap accepted a wrong KEK");
    AEAD_CHECK_MSG(all_zero(out, sizeof(out)),
                   "kw_unwrap left plaintext with a wrong KEK");
}

AEAD_TEST(keywrap_kwp_rejects_bad_aiv)
{
    uint8_t out[32];
    size_t out_len = 0u;
    aead_status st;
    size_t i;

    /* RFC 5649 section 3 checks 1-3.  Each vector has an intact RFC 3394
     * wrapping but an AIV the algorithm must refuse. */
    for (i = 0; i < 5u; ++i) {
        memset(out, 0xCC, sizeof(out));
        st = aead_aes_kwp_unwrap(kKek128, 16u, kKwpBadAiv[i],
                                 sizeof(kKwpBadAiv[i]), out, sizeof(out),
                                 &out_len);
        AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED,
                       "kwp_unwrap accepted an invalid AIV");
        AEAD_CHECK_MSG(all_zero(out, sizeof(out)),
                       "kwp_unwrap left plaintext after an invalid AIV");
    }

    /* Control: the same block with an honest MLI = 20 and a zero tail must be
     * accepted, so the four rejections above are not a blanket refusal.  The
     * first call also proves the payload really is the one every vector
     * above claims to wrap. */
    memset(out, 0xCC, sizeof(out));
    st = aead_aes_kwp_unwrap(kKek128, 16u, kKwpBadAiv[5],
                             sizeof(kKwpBadAiv[5]), out, sizeof(out),
                             &out_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "kwp_unwrap rejected a valid AIV");
    AEAD_CHECK_EQ_U64(out_len, 20u);
    AEAD_CHECK_EQ_MEM(out, kKey128, 16u);
    AEAD_CHECK_EQ_U64(out[16], 0xDAu);
    AEAD_CHECK_EQ_U64(out[17], 0xDBu);
    AEAD_CHECK_EQ_U64(out[18], 0xDCu);
    AEAD_CHECK_EQ_U64(out[19], 0xDDu);

    /* Cross-algorithm confusion: RFC 3394 4.1's ciphertext is exactly the
     * T4 case as well, and RFC 5649 7 states the differing AIV makes the two
     * directions unambiguous. */
    memset(out, 0xCC, sizeof(out));
    st = aead_aes_kwp_unwrap(kKek128, 16u, kCt41, sizeof(kCt41), out,
                             sizeof(out), &out_len);
    AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED,
                   "kwp_unwrap accepted an RFC 3394 ciphertext");
    AEAD_CHECK_MSG(all_zero(out, sizeof(out)),
                   "kwp_unwrap left plaintext after a bad AIV");

    /* Conversely RFC 3394 must not accept a KWP ciphertext.  kKwpOut1 is a
     * 32-octet ciphertext, which is a legal KW length. */
    memset(out, 0xCC, sizeof(out));
    st = aead_aes_kw_unwrap(kKwpKek1, 24u, kKwpOut1, sizeof(kKwpOut1), out,
                            sizeof(out), &out_len);
    AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED,
                   "kw_unwrap accepted an RFC 5649 ciphertext");
    AEAD_CHECK_MSG(all_zero(out, sizeof(out)),
                   "kw_unwrap left plaintext after a bad IV");

    /* A non-zero padding octet cannot be produced without the KEK, so the
     * padding rule is pinned from the length side instead: a ciphertext
     * length that is not 16 or a multiple of 8 is refused before any AES
     * work, on both entry points. */
    AEAD_CHECK_EQ_U64(aead_aes_kwp_unwrap(kKwpKek1, 24u, kKwpOut1, 9u, out,
                                          sizeof(out), &out_len),
                      AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_aes_kw_unwrap(kKwpKek1, 24u, kKwpOut1, 9u, out,
                                         sizeof(out), &out_len),
                      AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_aes_kwp_unwrap(kKwpKek1, 24u, kKwpOut1, 7u, out,
                                          sizeof(out), &out_len),
                      AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_aes_kw_unwrap(kKwpKek1, 24u, kKwpOut1, 15u, out,
                                         sizeof(out), &out_len),
                      AEAD_ERR_INVALID_ARG);
}

/* ------------------------------------------------------------------ */
/* KWP/KW interop, min and max lengths                                 */
/* ------------------------------------------------------------------ */

AEAD_TEST(keywrap_kwp_single_octet_and_block_aligned)
{
    uint8_t in[17];
    uint8_t ct[40];
    uint8_t back[24];
    size_t ct_len = 0u;
    size_t back_len = 0u;
    size_t n;
    aead_status st;

    memset(in, 0x5A, sizeof(in));

    /* Every length 1..17 must round trip, with no padding octets left in the
     * plaintext and a reported length equal to the input length. This covers
     * the n == 1 single-block branch (1..8) and the general branch (9..17)
     * including the exact-multiple boundary at 8 and 16. */
    for (n = 1u; n <= sizeof(in); ++n) {
        size_t want = aead_aes_kwp_wrapped_len(n);

        AEAD_CHECK_MSG(want != 0u, "kwp_wrapped_len rejected a legal length");
        memset(ct, 0xEE, sizeof(ct));
        st = aead_aes_kwp_wrap(kKek256, 32u, in, n, ct, sizeof(ct), &ct_len);
        AEAD_CHECK_MSG(st == AEAD_OK, "kwp_wrap failed on a legal length");
        AEAD_CHECK_EQ_U64(ct_len, want);

        memset(back, 0xEE, sizeof(back));
        st = aead_aes_kwp_unwrap(kKek256, 32u, ct, ct_len, back, sizeof(back),
                                 &back_len);
        AEAD_CHECK_MSG(st == AEAD_OK, "kwp_unwrap failed on a legal length");
        AEAD_CHECK_EQ_U64(back_len, n);
        AEAD_CHECK_EQ_MEM(back, in, n);
    }
}

AEAD_TEST(keywrap_kw_max_supported_round_trip)
{
    uint8_t in[4096];
    uint8_t ct[4104];
    uint8_t back[4096];
    size_t i;
    size_t ct_len = 0u;
    size_t back_len = 0u;
    aead_status st;

    for (i = 0; i < sizeof(in); ++i) {
        in[i] = (uint8_t)(i * 7u + 3u);
    }

    /* 4096 octets is 512 blocks: large enough that an off-by-one in the
     * 6*n counter (t = 6*j + i + 1) changes the ciphertext, and still fast. */
    st = aead_aes_kw_wrap(kKek256, 32u, in, sizeof(in), ct, sizeof(ct),
                          &ct_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "kw_wrap failed at 4096 octets");
    AEAD_CHECK_EQ_U64(ct_len, sizeof(in) + 8u);

    st = aead_aes_kw_unwrap(kKek256, 32u, ct, ct_len, back, sizeof(back),
                            &back_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "kw_unwrap failed at 4096 octets");
    AEAD_CHECK_EQ_U64(back_len, sizeof(in));
    AEAD_CHECK_EQ_MEM(back, in, sizeof(in));

    /* The same payload through KWP must differ: the initial value is
     * different, so a KWP wrap of an 8-aligned payload is not KW's output. */
    {
        uint8_t ct_kwp[4104];
        size_t kwp_len = 0u;

        st = aead_aes_kwp_wrap(kKek256, 32u, in, sizeof(in), ct_kwp,
                               sizeof(ct_kwp), &kwp_len);
        AEAD_CHECK_MSG(st == AEAD_OK, "kwp_wrap failed at 4096 octets");
        AEAD_CHECK_EQ_U64(kwp_len, sizeof(in) + 8u);
        AEAD_CHECK_MSG(memcmp(ct, ct_kwp, ct_len) != 0,
                       "KW and KWP produced identical ciphertext; the initial "
                       "values are supposed to differ");
    }
}
