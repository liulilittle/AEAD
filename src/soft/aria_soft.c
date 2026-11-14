/*
 * aria_soft.c -- portable ARIA (RFC 5794), 128-bit block, 12/14/16 rounds.
 *
 * ARIA is the Korean national block cipher (KS X 1213:2004, formerly KS X
 * 1213:2004/AMD 1).  RFC 5794 describes it for IETF use and RFC 6209 defines
 * the TLS cipher suites that carry it (TLS_RSA_WITH_ARIA_128_CBC_SHA256 and
 * relatives); ARIA-GCM and ARIA-CCM are specified in RFC 6209 and RFC 8269.
 *
 * The implementation follows the RFC section by section:
 *
 *   2.2    key schedule: KL/KR split, W0..W3 through a 3-round 256-bit
 *          Feistel, CK1..CK3 selected by key size, then ek1..ek(rounds+1)
 *          by 128-bit rotations; dk derived from ek with the A layer.
 *   2.3    data randomising: alternating FO/FE rounds and a final round that
 *          is SL2(x ^ ek_n) ^ ek_(n+1).
 *   2.4.1  FO(D,RK) = A(SL1(D ^ RK)), FE(D,RK) = A(SL2(D ^ RK)).
 *   2.4.2  SL1/SL2 and the four S-boxes.
 *   2.4.3  the A diffusion layer.
 *
 * The S-box tables below were extracted mechanically from the RFC 5794 text
 * (see .opencode/tmp/aria_extract.py) and cross-checked against the RFC's own
 * examples SB1(0x23) = 0x26 and SB4(0xef) = 0xd3 and against the stated
 * inverse relations SB3 = SB1^-1, SB4 = SB2^-1.  They are not retyped by hand.
 *
 * Structural facts worth stating precisely, because they are easy to get
 * wrong from memory:
 *   - SB1 is the AES S-box and SB3 is the AES inverse S-box.
 *   - SB2 is NOT the AES inverse S-box, and SB4 is not an affine transform of
 *     SB3.  SB1 and SB2 are both of the form M(x^-1) ^ c over GF(2^8) with the
 *     AES field polynomial 0x11b, but with different affine maps M, c; SB3 and
 *     SB4 are their inverses, so they are not of that form.  This was
 *     verified exhaustively (aria_structure.py) rather than assumed.
 *   - A is an involution (RFC 2.4.3).
 *
 * Constant-time status: this is the portable correctness fallback, in the same
 * position as sm4_soft.c.  The four S-boxes are 256-byte read-only tables
 * indexed by data, so an attacker who can observe which cache lines are
 * touched learns something about the plaintext.  There is no secret-dependent
 * branch and no other secret-dependent memory index.  A constant-time ARIA
 * needs a bitsliced round function with its own KAT and timing evidence; that
 * is deliberately not attempted here, and the same ruling as for SM4 (see the
 * header comment of sm4_soft.c) applies.
 *
 * Copyright waived (CC0-1.0).
 */
#include <aead/aead_aria.h>

#include "../core/aead_soft_internal.h"

#if defined(AEAD_ARCH_X86_64)
#  include "../x86/aead_x86_internal.h"
#endif

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Round keys are 128-bit values stored big-endian, so the RFC's 128-bit
 * rotations are plain word rotations (see aria_ror128). */
AEAD_STATIC_ASSERT(AEAD_ARIA_RK_BYTES == 272u, aria_rk_bytes);

/* ------------------------------------------------------------------ */
/* S-boxes (RFC 5794 section 2.4.2)                                    */
/* ------------------------------------------------------------------ */

static const uint8_t aead_aria_s1[256] = {
    0x63, 0x7c, 0x77, 0x7b, 0xf2, 0x6b, 0x6f, 0xc5,
    0x30, 0x01, 0x67, 0x2b, 0xfe, 0xd7, 0xab, 0x76,
    0xca, 0x82, 0xc9, 0x7d, 0xfa, 0x59, 0x47, 0xf0,
    0xad, 0xd4, 0xa2, 0xaf, 0x9c, 0xa4, 0x72, 0xc0,
    0xb7, 0xfd, 0x93, 0x26, 0x36, 0x3f, 0xf7, 0xcc,
    0x34, 0xa5, 0xe5, 0xf1, 0x71, 0xd8, 0x31, 0x15,
    0x04, 0xc7, 0x23, 0xc3, 0x18, 0x96, 0x05, 0x9a,
    0x07, 0x12, 0x80, 0xe2, 0xeb, 0x27, 0xb2, 0x75,
    0x09, 0x83, 0x2c, 0x1a, 0x1b, 0x6e, 0x5a, 0xa0,
    0x52, 0x3b, 0xd6, 0xb3, 0x29, 0xe3, 0x2f, 0x84,
    0x53, 0xd1, 0x00, 0xed, 0x20, 0xfc, 0xb1, 0x5b,
    0x6a, 0xcb, 0xbe, 0x39, 0x4a, 0x4c, 0x58, 0xcf,
    0xd0, 0xef, 0xaa, 0xfb, 0x43, 0x4d, 0x33, 0x85,
    0x45, 0xf9, 0x02, 0x7f, 0x50, 0x3c, 0x9f, 0xa8,
    0x51, 0xa3, 0x40, 0x8f, 0x92, 0x9d, 0x38, 0xf5,
    0xbc, 0xb6, 0xda, 0x21, 0x10, 0xff, 0xf3, 0xd2,
    0xcd, 0x0c, 0x13, 0xec, 0x5f, 0x97, 0x44, 0x17,
    0xc4, 0xa7, 0x7e, 0x3d, 0x64, 0x5d, 0x19, 0x73,
    0x60, 0x81, 0x4f, 0xdc, 0x22, 0x2a, 0x90, 0x88,
    0x46, 0xee, 0xb8, 0x14, 0xde, 0x5e, 0x0b, 0xdb,
    0xe0, 0x32, 0x3a, 0x0a, 0x49, 0x06, 0x24, 0x5c,
    0xc2, 0xd3, 0xac, 0x62, 0x91, 0x95, 0xe4, 0x79,
    0xe7, 0xc8, 0x37, 0x6d, 0x8d, 0xd5, 0x4e, 0xa9,
    0x6c, 0x56, 0xf4, 0xea, 0x65, 0x7a, 0xae, 0x08,
    0xba, 0x78, 0x25, 0x2e, 0x1c, 0xa6, 0xb4, 0xc6,
    0xe8, 0xdd, 0x74, 0x1f, 0x4b, 0xbd, 0x8b, 0x8a,
    0x70, 0x3e, 0xb5, 0x66, 0x48, 0x03, 0xf6, 0x0e,
    0x61, 0x35, 0x57, 0xb9, 0x86, 0xc1, 0x1d, 0x9e,
    0xe1, 0xf8, 0x98, 0x11, 0x69, 0xd9, 0x8e, 0x94,
    0x9b, 0x1e, 0x87, 0xe9, 0xce, 0x55, 0x28, 0xdf,
    0x8c, 0xa1, 0x89, 0x0d, 0xbf, 0xe6, 0x42, 0x68,
    0x41, 0x99, 0x2d, 0x0f, 0xb0, 0x54, 0xbb, 0x16
};

static const uint8_t aead_aria_s2[256] = {
    0xe2, 0x4e, 0x54, 0xfc, 0x94, 0xc2, 0x4a, 0xcc,
    0x62, 0x0d, 0x6a, 0x46, 0x3c, 0x4d, 0x8b, 0xd1,
    0x5e, 0xfa, 0x64, 0xcb, 0xb4, 0x97, 0xbe, 0x2b,
    0xbc, 0x77, 0x2e, 0x03, 0xd3, 0x19, 0x59, 0xc1,
    0x1d, 0x06, 0x41, 0x6b, 0x55, 0xf0, 0x99, 0x69,
    0xea, 0x9c, 0x18, 0xae, 0x63, 0xdf, 0xe7, 0xbb,
    0x00, 0x73, 0x66, 0xfb, 0x96, 0x4c, 0x85, 0xe4,
    0x3a, 0x09, 0x45, 0xaa, 0x0f, 0xee, 0x10, 0xeb,
    0x2d, 0x7f, 0xf4, 0x29, 0xac, 0xcf, 0xad, 0x91,
    0x8d, 0x78, 0xc8, 0x95, 0xf9, 0x2f, 0xce, 0xcd,
    0x08, 0x7a, 0x88, 0x38, 0x5c, 0x83, 0x2a, 0x28,
    0x47, 0xdb, 0xb8, 0xc7, 0x93, 0xa4, 0x12, 0x53,
    0xff, 0x87, 0x0e, 0x31, 0x36, 0x21, 0x58, 0x48,
    0x01, 0x8e, 0x37, 0x74, 0x32, 0xca, 0xe9, 0xb1,
    0xb7, 0xab, 0x0c, 0xd7, 0xc4, 0x56, 0x42, 0x26,
    0x07, 0x98, 0x60, 0xd9, 0xb6, 0xb9, 0x11, 0x40,
    0xec, 0x20, 0x8c, 0xbd, 0xa0, 0xc9, 0x84, 0x04,
    0x49, 0x23, 0xf1, 0x4f, 0x50, 0x1f, 0x13, 0xdc,
    0xd8, 0xc0, 0x9e, 0x57, 0xe3, 0xc3, 0x7b, 0x65,
    0x3b, 0x02, 0x8f, 0x3e, 0xe8, 0x25, 0x92, 0xe5,
    0x15, 0xdd, 0xfd, 0x17, 0xa9, 0xbf, 0xd4, 0x9a,
    0x7e, 0xc5, 0x39, 0x67, 0xfe, 0x76, 0x9d, 0x43,
    0xa7, 0xe1, 0xd0, 0xf5, 0x68, 0xf2, 0x1b, 0x34,
    0x70, 0x05, 0xa3, 0x8a, 0xd5, 0x79, 0x86, 0xa8,
    0x30, 0xc6, 0x51, 0x4b, 0x1e, 0xa6, 0x27, 0xf6,
    0x35, 0xd2, 0x6e, 0x24, 0x16, 0x82, 0x5f, 0xda,
    0xe6, 0x75, 0xa2, 0xef, 0x2c, 0xb2, 0x1c, 0x9f,
    0x5d, 0x6f, 0x80, 0x0a, 0x72, 0x44, 0x9b, 0x6c,
    0x90, 0x0b, 0x5b, 0x33, 0x7d, 0x5a, 0x52, 0xf3,
    0x61, 0xa1, 0xf7, 0xb0, 0xd6, 0x3f, 0x7c, 0x6d,
    0xed, 0x14, 0xe0, 0xa5, 0x3d, 0x22, 0xb3, 0xf8,
    0x89, 0xde, 0x71, 0x1a, 0xaf, 0xba, 0xb5, 0x81
};

static const uint8_t aead_aria_s3[256] = {
    0x52, 0x09, 0x6a, 0xd5, 0x30, 0x36, 0xa5, 0x38,
    0xbf, 0x40, 0xa3, 0x9e, 0x81, 0xf3, 0xd7, 0xfb,
    0x7c, 0xe3, 0x39, 0x82, 0x9b, 0x2f, 0xff, 0x87,
    0x34, 0x8e, 0x43, 0x44, 0xc4, 0xde, 0xe9, 0xcb,
    0x54, 0x7b, 0x94, 0x32, 0xa6, 0xc2, 0x23, 0x3d,
    0xee, 0x4c, 0x95, 0x0b, 0x42, 0xfa, 0xc3, 0x4e,
    0x08, 0x2e, 0xa1, 0x66, 0x28, 0xd9, 0x24, 0xb2,
    0x76, 0x5b, 0xa2, 0x49, 0x6d, 0x8b, 0xd1, 0x25,
    0x72, 0xf8, 0xf6, 0x64, 0x86, 0x68, 0x98, 0x16,
    0xd4, 0xa4, 0x5c, 0xcc, 0x5d, 0x65, 0xb6, 0x92,
    0x6c, 0x70, 0x48, 0x50, 0xfd, 0xed, 0xb9, 0xda,
    0x5e, 0x15, 0x46, 0x57, 0xa7, 0x8d, 0x9d, 0x84,
    0x90, 0xd8, 0xab, 0x00, 0x8c, 0xbc, 0xd3, 0x0a,
    0xf7, 0xe4, 0x58, 0x05, 0xb8, 0xb3, 0x45, 0x06,
    0xd0, 0x2c, 0x1e, 0x8f, 0xca, 0x3f, 0x0f, 0x02,
    0xc1, 0xaf, 0xbd, 0x03, 0x01, 0x13, 0x8a, 0x6b,
    0x3a, 0x91, 0x11, 0x41, 0x4f, 0x67, 0xdc, 0xea,
    0x97, 0xf2, 0xcf, 0xce, 0xf0, 0xb4, 0xe6, 0x73,
    0x96, 0xac, 0x74, 0x22, 0xe7, 0xad, 0x35, 0x85,
    0xe2, 0xf9, 0x37, 0xe8, 0x1c, 0x75, 0xdf, 0x6e,
    0x47, 0xf1, 0x1a, 0x71, 0x1d, 0x29, 0xc5, 0x89,
    0x6f, 0xb7, 0x62, 0x0e, 0xaa, 0x18, 0xbe, 0x1b,
    0xfc, 0x56, 0x3e, 0x4b, 0xc6, 0xd2, 0x79, 0x20,
    0x9a, 0xdb, 0xc0, 0xfe, 0x78, 0xcd, 0x5a, 0xf4,
    0x1f, 0xdd, 0xa8, 0x33, 0x88, 0x07, 0xc7, 0x31,
    0xb1, 0x12, 0x10, 0x59, 0x27, 0x80, 0xec, 0x5f,
    0x60, 0x51, 0x7f, 0xa9, 0x19, 0xb5, 0x4a, 0x0d,
    0x2d, 0xe5, 0x7a, 0x9f, 0x93, 0xc9, 0x9c, 0xef,
    0xa0, 0xe0, 0x3b, 0x4d, 0xae, 0x2a, 0xf5, 0xb0,
    0xc8, 0xeb, 0xbb, 0x3c, 0x83, 0x53, 0x99, 0x61,
    0x17, 0x2b, 0x04, 0x7e, 0xba, 0x77, 0xd6, 0x26,
    0xe1, 0x69, 0x14, 0x63, 0x55, 0x21, 0x0c, 0x7d
};

static const uint8_t aead_aria_s4[256] = {
    0x30, 0x68, 0x99, 0x1b, 0x87, 0xb9, 0x21, 0x78,
    0x50, 0x39, 0xdb, 0xe1, 0x72, 0x09, 0x62, 0x3c,
    0x3e, 0x7e, 0x5e, 0x8e, 0xf1, 0xa0, 0xcc, 0xa3,
    0x2a, 0x1d, 0xfb, 0xb6, 0xd6, 0x20, 0xc4, 0x8d,
    0x81, 0x65, 0xf5, 0x89, 0xcb, 0x9d, 0x77, 0xc6,
    0x57, 0x43, 0x56, 0x17, 0xd4, 0x40, 0x1a, 0x4d,
    0xc0, 0x63, 0x6c, 0xe3, 0xb7, 0xc8, 0x64, 0x6a,
    0x53, 0xaa, 0x38, 0x98, 0x0c, 0xf4, 0x9b, 0xed,
    0x7f, 0x22, 0x76, 0xaf, 0xdd, 0x3a, 0x0b, 0x58,
    0x67, 0x88, 0x06, 0xc3, 0x35, 0x0d, 0x01, 0x8b,
    0x8c, 0xc2, 0xe6, 0x5f, 0x02, 0x24, 0x75, 0x93,
    0x66, 0x1e, 0xe5, 0xe2, 0x54, 0xd8, 0x10, 0xce,
    0x7a, 0xe8, 0x08, 0x2c, 0x12, 0x97, 0x32, 0xab,
    0xb4, 0x27, 0x0a, 0x23, 0xdf, 0xef, 0xca, 0xd9,
    0xb8, 0xfa, 0xdc, 0x31, 0x6b, 0xd1, 0xad, 0x19,
    0x49, 0xbd, 0x51, 0x96, 0xee, 0xe4, 0xa8, 0x41,
    0xda, 0xff, 0xcd, 0x55, 0x86, 0x36, 0xbe, 0x61,
    0x52, 0xf8, 0xbb, 0x0e, 0x82, 0x48, 0x69, 0x9a,
    0xe0, 0x47, 0x9e, 0x5c, 0x04, 0x4b, 0x34, 0x15,
    0x79, 0x26, 0xa7, 0xde, 0x29, 0xae, 0x92, 0xd7,
    0x84, 0xe9, 0xd2, 0xba, 0x5d, 0xf3, 0xc5, 0xb0,
    0xbf, 0xa4, 0x3b, 0x71, 0x44, 0x46, 0x2b, 0xfc,
    0xeb, 0x6f, 0xd5, 0xf6, 0x14, 0xfe, 0x7c, 0x70,
    0x5a, 0x7d, 0xfd, 0x2f, 0x18, 0x83, 0x16, 0xa5,
    0x91, 0x1f, 0x05, 0x95, 0x74, 0xa9, 0xc1, 0x5b,
    0x4a, 0x85, 0x6d, 0x13, 0x07, 0x4f, 0x4e, 0x45,
    0xb2, 0x0f, 0xc9, 0x1c, 0xa6, 0xbc, 0xec, 0x73,
    0x90, 0x7b, 0xcf, 0x59, 0x8f, 0xa1, 0xf9, 0x2d,
    0xf2, 0xb1, 0x00, 0x94, 0x37, 0x9f, 0xd0, 0x2e,
    0x9c, 0x6e, 0x28, 0x3f, 0x80, 0xf0, 0x3d, 0xd3,
    0x25, 0x8a, 0xb5, 0xe7, 0x42, 0xb3, 0xc7, 0xea,
    0xf7, 0x4c, 0x11, 0x33, 0x03, 0xa2, 0xac, 0x60
};

/* ------------------------------------------------------------------ */
/* Layers (RFC 5794 section 2.4)                                       */
/* ------------------------------------------------------------------ */

/* SL1: SB1 SB2 SB3 SB4 repeated four times (RFC 2.4.2). */
static void aead_aria_sl1(uint8_t x[16])
{
    unsigned i;

    for (i = 0u; i < 16u; i += 4u) {
        x[i + 0u] = aead_aria_s1[x[i + 0u]];
        x[i + 1u] = aead_aria_s2[x[i + 1u]];
        x[i + 2u] = aead_aria_s3[x[i + 2u]];
        x[i + 3u] = aead_aria_s4[x[i + 3u]];
    }
}

/* SL2: SB3 SB4 SB1 SB2 repeated four times (RFC 2.4.2). */
static void aead_aria_sl2(uint8_t x[16])
{
    unsigned i;

    for (i = 0u; i < 16u; i += 4u) {
        x[i + 0u] = aead_aria_s3[x[i + 0u]];
        x[i + 1u] = aead_aria_s4[x[i + 1u]];
        x[i + 2u] = aead_aria_s1[x[i + 2u]];
        x[i + 3u] = aead_aria_s2[x[i + 3u]];
    }
}

/* A, the diffusion layer (RFC 2.4.3).  Involution: A(A(x)) == x. */
static void aead_aria_a(uint8_t x[16])
{
    uint8_t t[16];

    t[0]  = (uint8_t)(x[3]  ^ x[4]  ^ x[6]  ^ x[8]  ^ x[9]  ^ x[13] ^ x[14]);
    t[1]  = (uint8_t)(x[2]  ^ x[5]  ^ x[7]  ^ x[8]  ^ x[9]  ^ x[12] ^ x[15]);
    t[2]  = (uint8_t)(x[1]  ^ x[4]  ^ x[6]  ^ x[10] ^ x[11] ^ x[12] ^ x[15]);
    t[3]  = (uint8_t)(x[0]  ^ x[5]  ^ x[7]  ^ x[10] ^ x[11] ^ x[13] ^ x[14]);
    t[4]  = (uint8_t)(x[0]  ^ x[2]  ^ x[5]  ^ x[8]  ^ x[11] ^ x[14] ^ x[15]);
    t[5]  = (uint8_t)(x[1]  ^ x[3]  ^ x[4]  ^ x[9]  ^ x[10] ^ x[14] ^ x[15]);
    t[6]  = (uint8_t)(x[0]  ^ x[2]  ^ x[7]  ^ x[9]  ^ x[10] ^ x[12] ^ x[13]);
    t[7]  = (uint8_t)(x[1]  ^ x[3]  ^ x[6]  ^ x[8]  ^ x[11] ^ x[12] ^ x[13]);
    t[8]  = (uint8_t)(x[0]  ^ x[1]  ^ x[4]  ^ x[7]  ^ x[10] ^ x[13] ^ x[15]);
    t[9]  = (uint8_t)(x[0]  ^ x[1]  ^ x[5]  ^ x[6]  ^ x[11] ^ x[12] ^ x[14]);
    t[10] = (uint8_t)(x[2]  ^ x[3]  ^ x[5]  ^ x[6]  ^ x[8]  ^ x[13] ^ x[15]);
    t[11] = (uint8_t)(x[2]  ^ x[3]  ^ x[4]  ^ x[7]  ^ x[9]  ^ x[12] ^ x[14]);
    t[12] = (uint8_t)(x[1]  ^ x[2]  ^ x[6]  ^ x[7]  ^ x[9]  ^ x[11] ^ x[12]);
    t[13] = (uint8_t)(x[0]  ^ x[3]  ^ x[6]  ^ x[7]  ^ x[8]  ^ x[10] ^ x[13]);
    t[14] = (uint8_t)(x[0]  ^ x[3]  ^ x[4]  ^ x[5]  ^ x[9]  ^ x[11] ^ x[14]);
    t[15] = (uint8_t)(x[1]  ^ x[2]  ^ x[4]  ^ x[5]  ^ x[8]  ^ x[10] ^ x[15]);
    memcpy(x, t, sizeof(t));
}

static void aead_aria_xor(uint8_t x[16], const uint8_t y[16])
{
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        x[i] = (uint8_t)(x[i] ^ y[i]);
    }
}

/* FO(D,RK) = A(SL1(D ^ RK)); FE(D,RK) = A(SL2(D ^ RK)). */
static void aead_aria_fo(uint8_t x[16], const uint8_t rk[16])
{
    aead_aria_xor(x, rk);
    aead_aria_sl1(x);
    aead_aria_a(x);
}

static void aead_aria_fe(uint8_t x[16], const uint8_t rk[16])
{
    aead_aria_xor(x, rk);
    aead_aria_sl2(x);
    aead_aria_a(x);
}

/*
 * Right-rotate the 128-bit big-endian value `in` by `n` bits (0 < n < 128).
 * With the value split into four big-endian 32-bit words, out[i] takes the low
 * (32 - s) bits from word (i - q - 1) and the high s bits from word (i - q),
 * where n = 32*q + s.  Verified against RFC 5794 Appendix A.1's e1..e13.
 */
static void aead_aria_ror128(uint8_t out[16], const uint8_t in[16], unsigned n)
{
    uint32_t w[4];
    uint32_t r[4];
    unsigned q = n / 32u;
    unsigned s = n % 32u;
    unsigned i;

    for (i = 0u; i < 4u; i++) {
        w[i] = aead_load_be32(in + 4u * i);
    }
    for (i = 0u; i < 4u; i++) {
        uint32_t hi = w[(i + 4u - q) & 3u];

        if (s == 0u) {
            r[i] = hi;
        } else {
            r[i] = (hi >> s) | (w[(i + 4u - q - 1u) & 3u] << (32u - s));
        }
    }
    for (i = 0u; i < 4u; i++) {
        aead_store_be32(out + 4u * i, r[i]);
    }
    aead_secure_zero(w, sizeof(w));
    aead_secure_zero(r, sizeof(r));
}

/* ------------------------------------------------------------------ */
/* Key schedule (RFC 5794 section 2.2)                                 */
/* ------------------------------------------------------------------ */

/* CK1..CK3 are the first 384 bits of the fractional part of 1/pi (RFC 2.2);
 * which of the three is used depends on the key size. */
static const uint8_t aead_aria_c[3][16] = {
    { 0x51, 0x7c, 0xc1, 0xb7, 0x27, 0x22, 0x0a, 0x94,
      0xfe, 0x13, 0xab, 0xe8, 0xfa, 0x9a, 0x6e, 0xe0 },   /* C1 */
    { 0x6d, 0xb1, 0x4a, 0xcc, 0x9e, 0x21, 0xc8, 0x20,
      0xff, 0x28, 0xb1, 0xd5, 0xef, 0x5d, 0xe2, 0xb0 },   /* C2 */
    { 0xdb, 0x92, 0x37, 0x1d, 0x21, 0x26, 0xe9, 0x70,
      0x03, 0x24, 0x97, 0x75, 0x04, 0xe8, 0xc9, 0x0e }    /* C3 */
};

/*
 * ek1..ek17 from W0..W3 (RFC 5794 2.2).
 *
 * The RFC's list is four keys per rotation for the first four rotations, then
 * a single key for the last one:
 *
 *   ek1..ek4    Wj ^ (W(j+1) >>> 19)   (j = 0..2), (W0 >>> 19) ^ W3
 *   ek5..ek8    ... >>> 31 ...
 *   ek9..ek12   ... <<< 61 ...
 *   ek13..ek16  ... <<< 31 ...
 *   ek17        W0 ^ (W1 <<< 19)                 <- one key, not four
 *
 * Expressing the rotations as right rotations: <<<61 = >>>67, <<<31 = >>>97,
 * <<<19 = >>>109.  The final group's count is 1: writing four keys there would
 * run three 16-byte values past the end of the 17-key `ek` array.
 */
static void aead_aria_make_ek(uint8_t *ek, const uint8_t *w)
{
    static const unsigned rot[5] = { 19u, 31u, 67u, 97u, 109u };
    static const unsigned per_group[5] = { 4u, 4u, 4u, 4u, 1u };
    unsigned g;
    unsigned j;
    unsigned idx = 0u;

    for (g = 0u; g < 5u; g++) {
        for (j = 0u; j < per_group[g]; j++) {
            uint8_t *dst = ek + 16u * idx;

            if (j < 3u) {
                aead_aria_ror128(dst, w + 16u * (j + 1u), rot[g]);
                aead_aria_xor(dst, w + 16u * j);
            } else {
                aead_aria_ror128(dst, w, rot[g]);
                aead_aria_xor(dst, w + 48u);
            }
            idx++;
        }
    }
}

static void aead_aria_expand(uint8_t *ek, uint8_t *dk, const uint8_t *kb,
                             size_t klen, unsigned rounds)
{
    uint8_t w[64];
    uint8_t kr[16];
    const uint8_t *ck[3];
    unsigned i;

    memset(kr, 0, sizeof(kr));
    memset(w, 0, sizeof(w));
    memcpy(w, kb, 16u);
    if (klen > 16u) {
        memcpy(kr, kb + 16u, klen - 16u);
    }

    if (klen == AEAD_ARIA_KEY_SIZE_128) {
        ck[0] = aead_aria_c[0];
        ck[1] = aead_aria_c[1];
        ck[2] = aead_aria_c[2];
    } else if (klen == AEAD_ARIA_KEY_SIZE_192) {
        ck[0] = aead_aria_c[1];
        ck[1] = aead_aria_c[2];
        ck[2] = aead_aria_c[0];
    } else {
        ck[0] = aead_aria_c[2];
        ck[1] = aead_aria_c[0];
        ck[2] = aead_aria_c[1];
    }

    /* W0 = KL, W1 = FO(W0,CK1) ^ KR, W2 = FE(W1,CK2) ^ W0,
     * W3 = FO(W2,CK3) ^ W1. */
    memcpy(w + 16u, w, 16u);
    aead_aria_fo(w + 16u, ck[0]);
    aead_aria_xor(w + 16u, kr);

    memcpy(w + 32u, w + 16u, 16u);
    aead_aria_fe(w + 32u, ck[1]);
    aead_aria_xor(w + 32u, w);

    memcpy(w + 48u, w + 32u, 16u);
    aead_aria_fo(w + 48u, ck[2]);
    aead_aria_xor(w + 48u, w + 16u);

    aead_aria_make_ek(ek, w);

    /* dk1 = ek(n+1), dk(i) = A(ek(n+1-i)) for i = 2..n, dk(n+1) = ek1. */
    memcpy(dk, ek + 16u * rounds, 16u);
    for (i = 1u; i < rounds; i++) {
        memcpy(dk + 16u * i, ek + 16u * (rounds - i), 16u);
        aead_aria_a(dk + 16u * i);
    }
    memcpy(dk + 16u * rounds, ek, 16u);

    /* Round keys beyond rounds+1 are never read; clear them so the context
     * does not carry uninitialised bytes. */
    for (i = rounds + 1u; i < AEAD_ARIA_MAX_ROUND_KEYS; i++) {
        memset(ek + 16u * i, 0, 16u);
        memset(dk + 16u * i, 0, 16u);
    }

    aead_secure_zero(w, sizeof(w));
    aead_secure_zero(kr, sizeof(kr));
}

/* ------------------------------------------------------------------ */
/* Data randomising (RFC 5794 section 2.3)                             */
/* ------------------------------------------------------------------ */

static void aead_aria_crypt(uint8_t out[16], const uint8_t in[16],
                            const uint8_t *rk, unsigned rounds)
{
    uint8_t x[16];
    unsigned i;

    memcpy(x, in, 16u);
    for (i = 0u; i + 1u < rounds; i++) {
        if ((i & 1u) == 0u) {
            aead_aria_fo(x, rk + 16u * i);
        } else {
            aead_aria_fe(x, rk + 16u * i);
        }
    }
    /* Final round: C = SL2(P ^ ek_n) ^ ek_(n+1).  Decryption runs the same
     * shape over dk, where the last substitution is therefore SL2 as well. */
    aead_aria_xor(x, rk + 16u * (rounds - 1u));
    aead_aria_sl2(x);
    aead_aria_xor(x, rk + 16u * rounds);

    memcpy(out, x, 16u);
    aead_secure_zero(x, sizeof(x));
}

/* ------------------------------------------------------------------ */
/* Context validation                                                  */
/* ------------------------------------------------------------------ */

static unsigned aead_aria_rounds_for(size_t key_len)
{
    if (key_len == AEAD_ARIA_KEY_SIZE_128) {
        return 12u;
    }
    if (key_len == AEAD_ARIA_KEY_SIZE_192) {
        return 14u;
    }
    if (key_len == AEAD_ARIA_KEY_SIZE_256) {
        return 16u;
    }
    return 0u;
}

/* 1 when the context is usable.  A zero-filled context fails, and so does a
 * context whose rounds/key_len pair is inconsistent (a corrupted or forged
 * context must not be used to read past the round-key array). */
static int aead_aria_key_ok(const aead_aria_key *key)
{
    if (key == NULL) {
        return 0;
    }
    if (key->magic != AEAD_ARIA_KEY_MAGIC) {
        return 0;
    }
    if (aead_aria_rounds_for((size_t)key->key_len) != (unsigned)key->rounds) {
        return 0;
    }
    return key->rounds == 12u || key->rounds == 14u || key->rounds == 16u;
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

aead_status aead_aria_init(aead_aria_key *key, const uint8_t *key_bytes,
                           size_t key_len)
{
    unsigned rounds;

    if (key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    memset(key, 0, sizeof(*key));
    if (key_bytes == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    rounds = aead_aria_rounds_for(key_len);
    if (rounds == 0u) {
        return AEAD_ERR_KEY_LEN;
    }

    aead_aria_expand(key->ek, key->dk, key_bytes, key_len, rounds);
    key->rounds = (uint8_t)rounds;
    key->key_len = (uint8_t)key_len;
    key->magic = AEAD_ARIA_KEY_MAGIC;
    return AEAD_OK;
}

void aead_aria_clear(aead_aria_key *key)
{
    if (key != NULL) {
        aead_secure_zero(key, sizeof(*key));
    }
}

aead_status aead_aria_encrypt_block(const aead_aria_key *key,
                                    const uint8_t *in, uint8_t *out)
{
    uint8_t tmp[16];

    if (key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_aria_key_ok(key)) {
        return AEAD_ERR_STATE;
    }
    if (in != out && aead_ranges_overlap(in, 16u, out, 16u)) {
        return AEAD_ERR_OVERLAP;
    }
    aead_aria_crypt(tmp, in, key->ek, (unsigned)key->rounds);
    memcpy(out, tmp, 16u);
    aead_secure_zero(tmp, sizeof(tmp));
    return AEAD_OK;
}

aead_status aead_aria_decrypt_block(const aead_aria_key *key,
                                    const uint8_t *in, uint8_t *out)
{
    uint8_t tmp[16];

    if (key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_aria_key_ok(key)) {
        return AEAD_ERR_STATE;
    }
    if (in != out && aead_ranges_overlap(in, 16u, out, 16u)) {
        return AEAD_ERR_OVERLAP;
    }
    aead_aria_crypt(tmp, in, key->dk, (unsigned)key->rounds);
    memcpy(out, tmp, 16u);
    aead_secure_zero(tmp, sizeof(tmp));
    return AEAD_OK;
}

static aead_status aead_aria_blocks(const aead_aria_key *key, int decrypt,
                                    const uint8_t *in, uint8_t *out,
                                    size_t nblocks)
{
    const uint8_t *rk;
    unsigned rounds;
    size_t i;

    if (!aead_aria_key_ok(key)) {
        return key == NULL ? AEAD_ERR_NULL_PTR : AEAD_ERR_STATE;
    }
    if (nblocks == 0u) {
        return AEAD_OK;
    }
    if (in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (nblocks > ((size_t)-1) / 16u) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (in != out && aead_ranges_overlap(in, nblocks * 16u, out,
                                         nblocks * 16u)) {
        return AEAD_ERR_OVERLAP;
    }

    rk = decrypt != 0 ? key->dk : key->ek;
    rounds = (unsigned)key->rounds;

#if defined(AEAD_ARCH_X86_64) || defined(AEAD_ARCH_ARM64)
    /*
     * Accelerated path: the latched backend's ARIA kernel, when the CPU can run
     * it and the call has at least one whole 16-block group.  The kernel
     * consumes only whole groups and returns how many it took, so the loop
     * below finishes the remainder with the portable kernel.  ARIA carries its
     * own key context rather than an aead_key, so there is no backend in the
     * header to latch, so the backend is resolved each call: a forced backend
     * wins (aead_cpu.h "forces every context created afterwards"), otherwise
     * the CPU's best table is used (the table is read-only after init, so this
     * is a load and an indirect call).
     */
    {
        aead_backend chosen = aead_backend_forced();
        const aead_backend_ops *ops;

        if (chosen == AEAD_BACKEND_AUTO) {
            chosen = aead_backend_best();
        }
        ops = aead_ops_for(chosen);
        if (nblocks >= 16u && ops->aria_blocks != NULL) {
            size_t done = ops->aria_blocks(out, in, nblocks, rk, rounds);

            in += 16u * done;
            out += 16u * done;
            nblocks -= done;
        }
    }
#endif

    for (i = 0u; i < nblocks; i++) {
        uint8_t tmp[16];

        aead_aria_crypt(tmp, in + 16u * i, rk, rounds);
        memcpy(out + 16u * i, tmp, 16u);
        aead_secure_zero(tmp, sizeof(tmp));
    }
    return AEAD_OK;
}

aead_status aead_aria_encrypt_blocks(const aead_aria_key *key,
                                     const uint8_t *in, uint8_t *out,
                                     size_t nblocks)
{
    return aead_aria_blocks(key, 0, in, out, nblocks);
}

aead_status aead_aria_decrypt_blocks(const aead_aria_key *key,
                                     const uint8_t *in, uint8_t *out,
                                     size_t nblocks)
{
    return aead_aria_blocks(key, 1, in, out, nblocks);
}

static aead_status aead_aria_ecb(const aead_aria_key *key, int decrypt,
                                 const uint8_t *in, size_t len, uint8_t *out,
                                 size_t out_cap)
{
    if (len == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if ((len % AEAD_ARIA_BLOCK_SIZE) != 0u) {
        return AEAD_ERR_INCOMPLETE_BLOCK;
    }
    if (out_cap < len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    return aead_aria_blocks(key, decrypt, in, out, len / AEAD_ARIA_BLOCK_SIZE);
}

aead_status aead_aria_ecb_encrypt(const aead_aria_key *key, const uint8_t *in,
                                  size_t len, uint8_t *out, size_t out_cap)
{
    return aead_aria_ecb(key, 0, in, len, out, out_cap);
}

aead_status aead_aria_ecb_decrypt(const aead_aria_key *key, const uint8_t *in,
                                  size_t len, uint8_t *out, size_t out_cap)
{
    return aead_aria_ecb(key, 1, in, len, out, out_cap);
}
