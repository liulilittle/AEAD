/*
 * aead_aegis.c -- AEGIS-128L, AEGIS-256 and the parallel X2/X4 modes.
 *
 * Reference: RFC 10032, "AEGIS Family of Authenticated Encryption Algorithms".
 * Every algorithm detail below cites the section of that document it comes
 * from; tests/aead/test_aead_extra.c checks the implementation against every
 * vector in RFC 10032 Appendix A.2 through A.7.
 *
 * SCOPE
 *   AEGIS-128L   D = 1, 1024-bit state, 256-bit rate, 16-byte key / nonce
 *   AEGIS-256    D = 1,  768-bit state, 128-bit rate, 32-byte key / nonce
 *   AEGIS-128X2  D = 2, two parallel AEGIS-128L instances
 *   AEGIS-128X4  D = 4, four parallel AEGIS-128L instances
 *   AEGIS-256X2  D = 2, two parallel AEGIS-256 instances
 *   AEGIS-256X4  D = 4, four parallel AEGIS-256 instances
 *
 * RFC 10032 section 5.6: "AEGIS-128X and AEGIS-256X with a degree of 1 are
 * identical to AEGIS-128L and AEGIS-256".  The code therefore has ONE core
 * parameterised by (base, D); the six public ids are six parameter sets, and
 * the D = 1 context mask is all zero exactly as the non-parallel sections
 * (3.4 and 4.4) describe.
 *
 * STATE LAYOUT
 *   A "group" holds `lanes` parallel instances.  Register j of the group is
 *   `lanes` 128-bit AES blocks, instance i occupying bytes [16i, 16i+16).  That
 *   is the layout RFC 10032 section 5.6 recommends ("V can be represented as
 *   eight 256-bit registers when D = 2"), so one group is one vector register
 *   per state block and VAES applies to all lanes of a register at once.
 *
 * BACKEND LADDER (runtime gated; an unsupported instruction is never executed)
 *   VAES + AVX-512 (4 lanes/register) -> VAES + AVX2 (2 lanes/register)
 *   -> AES-NI (1 lane/register, D groups) -> portable C99.
 *
 * TAG LENGTH: RFC 10032 sections 3.9, 4.9, 5.4.7 and 5.5.7 define a 128-bit and
 * a 256-bit tag.  Both are produced; the state work is identical.
 *
 * Copyright waived (CC0-1.0).
 */

#include <aead/aead_aead_extra.h>
#include <aead/aead_cpu.h>

#include "aead_extra_internal.h"
#include "aead_modes_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(__x86_64__) || defined(_M_X64)
#  define AEGIS_X86 1
#else
#  define AEGIS_X86 0
#endif

#if AEGIS_X86 && (defined(__GNUC__) || defined(__clang__))
#  define AEGIS_SIMD 1
#  include <immintrin.h>
#  define AEGIS_TARGET(x) __attribute__((target(x)))
#else
#  define AEGIS_SIMD 0
#  define AEGIS_TARGET(x)
#endif

/* Engine selector override for the verification builds that run every engine
 * against the same RFC vectors:
 *   0 = auto, 1 = portable, 2 = AES-NI, 3 = VAES-256, 4 = VAES-512. */
#ifndef AEGIS_FORCE_ENGINE
#  define AEGIS_FORCE_ENGINE 0
#endif

/* ------------------------------------------------------------------ */
/* Parameters                                                          */
/* ------------------------------------------------------------------ */

#define AEGIS_MAX_LEN (((uint64_t)1u << 61) - 1u) /* RFC 10032 3: P_MAX/A_MAX */

typedef struct aegis_desc {
    uint8_t key_len;
    uint8_t nonce_len;
    uint8_t base;   /* 0 = AEGIS-128L family, 1 = AEGIS-256 family */
    uint8_t d;      /* parallelism degree (RFC 10032 5.1)           */
} aegis_desc;

static const aegis_desc g_aegis_desc[AEAD_EXTRA_COUNT] = {
    { 0u,  0u,  0u, 0u },  /* AEAD_EXTRA_NONE */
    { 16u, 16u, 0u, 1u },  /* AEAD_EXTRA_AEGIS128L  */
    { 32u, 32u, 1u, 1u },  /* AEAD_EXTRA_AEGIS256   */
    { 16u, 16u, 0u, 2u },  /* AEAD_EXTRA_AEGIS128X2 */
    { 16u, 16u, 0u, 4u },  /* AEAD_EXTRA_AEGIS128X4 */
    { 32u, 32u, 1u, 2u },  /* AEAD_EXTRA_AEGIS256X2 */
    { 32u, 32u, 1u, 4u },  /* AEAD_EXTRA_AEGIS256X4 */
    { 0u,  0u,  0u, 0u },  /* AEAD_EXTRA_XAES_256_GCM (aead_xaes.c) */
    { 0u,  0u,  0u, 0u }   /* AEAD_EXTRA_ASCON_AEAD128 (aead_ascon.c) */
};

/* RFC 10032 3.9: the tag is 128 or 256 bits. */
static int aegis_tag_ok(size_t tag_len)
{
    return tag_len == 16u || tag_len == 32u;
}

/* Algorithm rate in bytes (RFC 10032 5.1: R). */
static size_t aegis_rate(int base, unsigned d)
{
    return (base == 0) ? 32u * (size_t)d : 16u * (size_t)d;
}

/* ------------------------------------------------------------------ */
/* Constants (RFC 10032 section 2)                                     */
/* ------------------------------------------------------------------ */

static const uint8_t AEGIS_C0[16] = {
    0x00u, 0x01u, 0x01u, 0x02u, 0x03u, 0x05u, 0x08u, 0x0du,
    0x15u, 0x22u, 0x37u, 0x59u, 0x90u, 0xe9u, 0x79u, 0x62u
};

static const uint8_t AEGIS_C1[16] = {
    0xdbu, 0x3du, 0x18u, 0x55u, 0x6du, 0xc2u, 0x2fu, 0xf1u,
    0x20u, 0x11u, 0x31u, 0x42u, 0x73u, 0xb5u, 0x28u, 0xddu
};

/* ------------------------------------------------------------------ */
/* Portable AES round function (RFC 10032 section 2: AESRound)          */
/* ------------------------------------------------------------------ */

/*
 * AESRound(in, rk) = MixColumns(ShiftRows(SubBytes(in))) ^ rk.
 *
 * SubBytes is computed arithmetically, S(x) = A(inv(x)) ^ 0x63, following the
 * policy of src/soft/aes_soft.c: no 256-byte table that would make this a
 * cache-timing key-recovery oracle.  Fallback path only.
 */

#define AEGIS_AES_POLY 0x1bu

static uint8_t aegis_xtime(uint8_t x)
{
    uint32_t hi = (uint32_t)(x >> 7);

    return (uint8_t)((((uint32_t)x << 1) & 0xffu)
                     ^ (AEGIS_AES_POLY & (0u - hi)));
}

static uint8_t aegis_gmul(uint8_t a, uint8_t b)
{
    uint32_t acc = 0u;
    uint32_t aa = (uint32_t)a;
    uint32_t bb = (uint32_t)b;
    unsigned i;

    for (i = 0u; i < 8u; i++) {
        uint32_t bit = bb & 1u;
        uint32_t hi;

        acc ^= aa & (0u - bit);
        hi = (aa >> 7) & 1u;
        aa = ((aa << 1) & 0xffu) ^ (AEGIS_AES_POLY & (0u - hi));
        bb >>= 1;
    }
    return (uint8_t)acc;
}

static uint8_t aegis_inv(uint8_t a)
{
    uint8_t r = 1u;
    unsigned i;

    for (i = 0u; i < 8u; i++) {
        r = aegis_gmul(r, r);
        if (i < 7u) {
            r = aegis_gmul(r, a);
        }
    }
    return r;
}

static uint8_t aegis_rotl8(uint8_t x, unsigned n)
{
    return (uint8_t)(((uint32_t)x << n) | ((uint32_t)x >> (8u - n)));
}

static uint8_t aegis_sbox(uint8_t x)
{
    uint8_t b = aegis_inv(x);

    return (uint8_t)(b ^ aegis_rotl8(b, 1u) ^ aegis_rotl8(b, 2u)
                     ^ aegis_rotl8(b, 3u) ^ aegis_rotl8(b, 4u) ^ 0x63u);
}

/* out = AESRound(in, rk).  out may alias in. */
static void aegis_aesround_soft(uint8_t out[16], const uint8_t in[16],
                                const uint8_t rk[16])
{
    uint8_t t[16];
    uint8_t s[16];
    unsigned c;
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        t[i] = aegis_sbox(in[i]);
    }
    /* ShiftRows.  The AES state is column-major: byte 4c+r is row r, column c,
     * and row r rotates left by r. */
    for (c = 0u; c < 4u; c++) {
        for (i = 0u; i < 4u; i++) {
            s[4u * c + i] = t[4u * ((c + i) & 3u) + i];
        }
    }
    /* MixColumns, one column at a time. */
    for (c = 0u; c < 4u; c++) {
        uint8_t a0 = s[4u * c + 0u];
        uint8_t a1 = s[4u * c + 1u];
        uint8_t a2 = s[4u * c + 2u];
        uint8_t a3 = s[4u * c + 3u];

        out[4u * c + 0u] = (uint8_t)(aegis_xtime(a0) ^ aegis_xtime(a1) ^ a1
                                     ^ a2 ^ a3 ^ rk[4u * c + 0u]);
        out[4u * c + 1u] = (uint8_t)(a0 ^ aegis_xtime(a1) ^ aegis_xtime(a2)
                                     ^ a2 ^ a3 ^ rk[4u * c + 1u]);
        out[4u * c + 2u] = (uint8_t)(a0 ^ a1 ^ aegis_xtime(a2)
                                     ^ aegis_xtime(a3) ^ a3
                                     ^ rk[4u * c + 2u]);
        out[4u * c + 3u] = (uint8_t)(aegis_xtime(a0) ^ a0 ^ a1 ^ a2
                                     ^ aegis_xtime(a3) ^ rk[4u * c + 3u]);
    }
}

/* ------------------------------------------------------------------ */
/* Lane-level primitives                                               */
/* ------------------------------------------------------------------ */

/* RFC 10032 3.3 (AEGIS-128L Update).  Reads the old state only. */
static void aegis_upd128_soft(uint8_t v[8][16], const uint8_t m0[16],
                              const uint8_t m1[16])
{
    uint8_t t[8][16];
    uint8_t x[16];
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        x[i] = (uint8_t)(v[0][i] ^ m0[i]);
    }
    aegis_aesround_soft(t[0], v[7], x);
    aegis_aesround_soft(t[1], v[0], v[1]);
    aegis_aesround_soft(t[2], v[1], v[2]);
    aegis_aesround_soft(t[3], v[2], v[3]);
    for (i = 0u; i < 16u; i++) {
        x[i] = (uint8_t)(v[4][i] ^ m1[i]);
    }
    aegis_aesround_soft(t[4], v[3], x);
    aegis_aesround_soft(t[5], v[4], v[5]);
    aegis_aesround_soft(t[6], v[5], v[6]);
    aegis_aesround_soft(t[7], v[6], v[7]);
    for (i = 0u; i < 8u; i++) {
        memcpy(v[i], t[i], 16u);
    }
}

/* RFC 10032 4.3 (AEGIS-256 Update). */
static void aegis_upd256_soft(uint8_t v[8][16], const uint8_t m[16])
{
    uint8_t t[8][16];
    uint8_t x[16];
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        x[i] = (uint8_t)(v[0][i] ^ m[i]);
    }
    aegis_aesround_soft(t[0], v[5], x);
    aegis_aesround_soft(t[1], v[0], v[1]);
    aegis_aesround_soft(t[2], v[1], v[2]);
    aegis_aesround_soft(t[3], v[2], v[3]);
    aegis_aesround_soft(t[4], v[3], v[4]);
    aegis_aesround_soft(t[5], v[4], v[5]);
    for (i = 0u; i < 6u; i++) {
        memcpy(v[i], t[i], 16u);
    }
}

/*
 * RFC 10032 3.6 / 4.6 (Enc keystream).  `v` points at 8 consecutive 16-byte
 * registers (the lane's state); `z` receives 2 blocks for the 128L family and
 * 1 block for AEGIS-256.
 */
static void aegis_ks_lane(const uint8_t *v, int base, uint8_t *z)
{
    unsigned i;

    if (base == 0) {
        for (i = 0u; i < 16u; i++) {
            z[i] = (uint8_t)(v[16u + i] ^ v[6u * 16u + i]
                             ^ (uint8_t)(v[2u * 16u + i] & v[3u * 16u + i]));
            z[16u + i] = (uint8_t)(v[2u * 16u + i] ^ v[5u * 16u + i]
                                   ^ (uint8_t)(v[6u * 16u + i]
                                               & v[7u * 16u + i]));
        }
    } else {
        for (i = 0u; i < 16u; i++) {
            z[i] = (uint8_t)(v[16u + i] ^ v[4u * 16u + i] ^ v[5u * 16u + i]
                             ^ (uint8_t)(v[2u * 16u + i] & v[3u * 16u + i]));
        }
    }
}

/* ------------------------------------------------------------------ */
/* Lane-level initialisation (RFC 10032 3.4 / 4.4 / 5.4.2 / 5.5.2)      */
/* ------------------------------------------------------------------ */

/*
 * `ctx` is the context separator of RFC 10032 5.1: Byte(i) || Byte(D - 1)
 * followed by 112 zero bits.  For D = 1 it is all zero, which makes this the
 * non-parallel init of sections 3.4 and 4.4 with no second code path.
 */
static void aegis_init_lane(uint8_t v[8][16], int base, const uint8_t *key,
                            const uint8_t *nonce, const uint8_t ctx[16])
{
    unsigned i;
    unsigned r;

    /* AEGIS-256 has six registers; the two spare slots are kept zero so a
     * register-major store never exposes uninitialised stack. */
    memset(v, 0, 8u * 16u);

    if (base == 0) {
        /* 3.4 / 5.4.2 */
        for (i = 0u; i < 16u; i++) {
            v[0][i] = (uint8_t)(key[i] ^ nonce[i]);
            v[4][i] = (uint8_t)(key[i] ^ nonce[i]);
            v[5][i] = (uint8_t)(key[i] ^ AEGIS_C0[i]);
            v[6][i] = (uint8_t)(key[i] ^ AEGIS_C1[i]);
            v[7][i] = (uint8_t)(key[i] ^ AEGIS_C0[i]);
        }
        memcpy(v[1], AEGIS_C1, 16u);
        memcpy(v[2], AEGIS_C0, 16u);
        memcpy(v[3], AEGIS_C1, 16u);
        for (r = 0u; r < 10u; r++) {
            for (i = 0u; i < 16u; i++) {
                v[3][i] = (uint8_t)(v[3][i] ^ ctx[i]);
                v[7][i] = (uint8_t)(v[7][i] ^ ctx[i]);
            }
            aegis_upd128_soft(v, nonce, key);
        }
    } else {
        /* 4.4 / 5.5.2 */
        uint8_t k0n0[16];
        uint8_t k1n1[16];

        for (i = 0u; i < 16u; i++) {
            k0n0[i] = (uint8_t)(key[i] ^ nonce[i]);
            k1n1[i] = (uint8_t)(key[16u + i] ^ nonce[16u + i]);
            v[0][i] = k0n0[i];
            v[1][i] = k1n1[i];
            v[4][i] = (uint8_t)(key[i] ^ AEGIS_C0[i]);
            v[5][i] = (uint8_t)(key[16u + i] ^ AEGIS_C1[i]);
        }
        memcpy(v[2], AEGIS_C1, 16u);
        memcpy(v[3], AEGIS_C0, 16u);
        for (r = 0u; r < 4u; r++) {
            for (i = 0u; i < 16u; i++) {
                v[3][i] = (uint8_t)(v[3][i] ^ ctx[i]);
                v[5][i] = (uint8_t)(v[5][i] ^ ctx[i]);
            }
            aegis_upd256_soft(v, key);
            for (i = 0u; i < 16u; i++) {
                v[3][i] = (uint8_t)(v[3][i] ^ ctx[i]);
                v[5][i] = (uint8_t)(v[5][i] ^ ctx[i]);
            }
            aegis_upd256_soft(v, key + 16);
            for (i = 0u; i < 16u; i++) {
                v[3][i] = (uint8_t)(v[3][i] ^ ctx[i]);
                v[5][i] = (uint8_t)(v[5][i] ^ ctx[i]);
            }
            aegis_upd256_soft(v, k0n0);
            for (i = 0u; i < 16u; i++) {
                v[3][i] = (uint8_t)(v[3][i] ^ ctx[i]);
                v[5][i] = (uint8_t)(v[5][i] ^ ctx[i]);
            }
            aegis_upd256_soft(v, k1n1);
        }
    }
}

/*
 * Initialise `lanes` lanes of a group whose register stride is `stride` bytes.
 * The state is laid out register-major, lane-minor, which is the canonical
 * byte order of one rate block.
 */
static void aegis_init_lanes(uint8_t *dst, size_t stride, unsigned lanes,
                             int base, unsigned d, unsigned lane0,
                             const uint8_t *key, const uint8_t *nonce)
{
    unsigned lane;
    unsigned j;

    for (lane = 0u; lane < lanes; lane++) {
        uint8_t ctx[16];
        uint8_t lv[8][16];

        memset(ctx, 0, sizeof(ctx));
        ctx[0] = (uint8_t)(lane0 + lane);
        ctx[1] = (uint8_t)(d - 1u);
        aegis_init_lane(lv, base, key, nonce, ctx);
        for (j = 0u; j < 8u; j++) {
            memcpy(dst + j * stride + 16u * (size_t)lane, lv[j], 16u);
        }
    }
}

/* ------------------------------------------------------------------ */
/* Engine interface                                                    */
/* ------------------------------------------------------------------ */

typedef struct aegis_engine {
    unsigned lanes;  /* parallel instances held by one state object */
    void (*init)(void *st, int base, unsigned d, unsigned lane0,
                 const uint8_t *key, const uint8_t *nonce);
    /* Absorb one full rate block (RFC 10032 3.5 / 4.5 / 5.4.3 / 5.5.3). */
    void (*update)(void *st, int base, unsigned d, unsigned lane0,
                   const uint8_t *m);
    /* Write the group keystream for the current state into `z` at the group's
     * lane offsets, without updating. */
    void (*ks)(const void *st, int base, unsigned d, unsigned lane0,
               uint8_t *z);
    /* Encrypt or decrypt `nblocks` full rate blocks (RFC 10032 3.6/3.7). */
    void (*crypt)(void *st, int base, unsigned d, unsigned lane0,
                  const uint8_t *in, uint8_t *out, size_t nblocks, int dec);
    /* Write the group state in canonical (register-major, lane-minor) order. */
    void (*store)(const void *st, unsigned lanes, uint8_t *out);
} aegis_engine;

/* One group of up to four lanes: 8 registers x 4 lanes x 16 bytes. */
typedef union aegis_group_u {
    uint8_t b[512];
#if AEGIS_SIMD
    __m128i x[8];
    __m256i y[8];
    __m512i z[8];
#endif
} aegis_group;

/* ------------------------------------------------------------------ */
/* Portable engine (any lane count)                                    */
/* ------------------------------------------------------------------ */

static void soft_init(void *stp, int base, unsigned d, unsigned lane0,
                      const uint8_t *key, const uint8_t *nonce)
{
    aegis_init_lanes((uint8_t *)stp, 64u, 4u, base, d, lane0, key, nonce);
}

/* Copy the lanes of a group into per-lane working copies. */
static void soft_load(uint8_t lv[4][8][16], const uint8_t *v, unsigned lanes)
{
    unsigned lane;
    unsigned j;

    for (lane = 0u; lane < lanes; lane++) {
        for (j = 0u; j < 8u; j++) {
            memcpy(lv[lane][j], v + (j * 4u + lane) * 16u, 16u);
        }
    }
}

static void soft_save(uint8_t *v, uint8_t lv[4][8][16], unsigned lanes)
{
    unsigned lane;
    unsigned j;

    for (lane = 0u; lane < lanes; lane++) {
        for (j = 0u; j < 8u; j++) {
            memcpy(v + (j * 4u + lane) * 16u, lv[lane][j], 16u);
        }
    }
}

static void soft_update(void *stp, int base, unsigned d, unsigned lane0,
                        const uint8_t *m)
{
    uint8_t *v = (uint8_t *)stp;
    uint8_t lv[4][8][16];
    unsigned lane;

    soft_load(lv, v, d);
    for (lane = 0u; lane < d; lane++) {
        if (base == 0) {
            aegis_upd128_soft(lv[lane], m + 16u * (size_t)(lane0 + lane),
                              m + 16u * (size_t)d
                                  + 16u * (size_t)(lane0 + lane));
        } else {
            aegis_upd256_soft(lv[lane], m + 16u * (size_t)(lane0 + lane));
        }
    }
    soft_save(v, lv, d);
    aead_secure_zero(lv, sizeof(lv));
}

static void soft_ks(const void *stp, int base, unsigned d, unsigned lane0,
                    uint8_t *z)
{
    const uint8_t *v = (const uint8_t *)stp;
    unsigned lane;

    for (lane = 0u; lane < d; lane++) {
        uint8_t lv[8][16];
        uint8_t lz[32];
        unsigned j;
        unsigned i;

        for (j = 0u; j < 8u; j++) {
            memcpy(lv[j], v + (j * 4u + lane) * 16u, 16u);
        }
        aegis_ks_lane(&lv[0][0], base, lz);
        for (i = 0u; i < 16u; i++) {
            z[16u * (size_t)(lane0 + lane) + i] = lz[i];
            if (base == 0) {
                z[16u * (size_t)d + 16u * (size_t)(lane0 + lane) + i] =
                    lz[16u + i];
            }
        }
    }
}

static void soft_crypt(void *stp, int base, unsigned d, unsigned lane0,
                       const uint8_t *in, uint8_t *out, size_t nblocks,
                       int dec)
{
    uint8_t *v = (uint8_t *)stp;
    size_t rate = aegis_rate(base, d);
    uint8_t lv[4][8][16];
    size_t b;
    unsigned lane;

    soft_load(lv, v, d);
    for (b = 0u; b < nblocks; b++) {
        const uint8_t *ib = in + b * rate;
        uint8_t *ob = out + b * rate;

        for (lane = 0u; lane < d; lane++) {
            uint8_t z[32];
            uint8_t p0[16];
            uint8_t p1[16];
            unsigned i;

            aegis_ks_lane(&lv[lane][0][0], base, z);
            for (i = 0u; i < 16u; i++) {
                p0[i] = ib[16u * (size_t)(lane0 + lane) + i];
            }
            if (dec) {
                for (i = 0u; i < 16u; i++) {
                    p0[i] = (uint8_t)(p0[i] ^ z[i]);
                    ob[16u * (size_t)(lane0 + lane) + i] = p0[i];
                }
            } else {
                for (i = 0u; i < 16u; i++) {
                    ob[16u * (size_t)(lane0 + lane) + i] =
                        (uint8_t)(p0[i] ^ z[i]);
                }
            }
            if (base == 0) {
                for (i = 0u; i < 16u; i++) {
                    p1[i] = ib[16u * (size_t)d
                              + 16u * (size_t)(lane0 + lane) + i];
                }
                if (dec) {
                    for (i = 0u; i < 16u; i++) {
                        p1[i] = (uint8_t)(p1[i] ^ z[16u + i]);
                        ob[16u * (size_t)d
                           + 16u * (size_t)(lane0 + lane) + i] = p1[i];
                    }
                } else {
                    for (i = 0u; i < 16u; i++) {
                        ob[16u * (size_t)d
                           + 16u * (size_t)(lane0 + lane) + i] =
                            (uint8_t)(p1[i] ^ z[16u + i]);
                    }
                }
                aegis_upd128_soft(lv[lane], p0, p1);
            } else {
                aegis_upd256_soft(lv[lane], p0);
            }
        }
    }
    soft_save(v, lv, d);
}

static void soft_store(const void *stp, unsigned lanes, uint8_t *out)
{
    unsigned lane;
    unsigned j;

    for (lane = 0u; lane < lanes; lane++) {
        for (j = 0u; j < 8u; j++) {
            memcpy(out + (j * lanes + lane) * 16u,
                   (const uint8_t *)stp + (j * 4u + lane) * 16u, 16u);
        }
    }
}

static const aegis_engine g_soft = {
    1u, soft_init, soft_update, soft_ks, soft_crypt, soft_store
};

/* ------------------------------------------------------------------ */
/* SIMD engines                                                        */
/* ------------------------------------------------------------------ */

#if AEGIS_SIMD

/*
 * One generated body per vector width.  VT is the register type, NL the lane
 * count, and LD/ST/XO/AN/AE the load, store, xor, and and AES-round
 * intrinsics.  The formulas are transcribed from RFC 10032 sections 3.3, 3.6,
 * 3.7, 4.3, 4.6, 4.7, 5.4.1 and 5.5.1 with one instruction per lane.
 */
#define AEGIS_DEFINE_SIMD(SUF, VT, NL, LD, ST, XO, AN, AE, TGT)                \
                                                                              \
typedef struct SUF##_state { VT v[8]; } SUF##_state;                          \
                                                                              \
static TGT void SUF##_init(void *stp, int base, unsigned d, unsigned lane0,    \
                           const uint8_t *key, const uint8_t *nonce)          \
{                                                                             \
    SUF##_state *st = (SUF##_state *)stp;                                     \
    uint8_t blk[8][64];                                                       \
    unsigned j;                                                               \
    aegis_init_lanes(&blk[0][0], 64u, NL, base, d, lane0, key, nonce);        \
    for (j = 0u; j < 8u; j++) {                                               \
        st->v[j] = LD(&blk[j][0]);                                            \
    }                                                                         \
    aead_secure_zero(blk, sizeof(blk));                                       \
}                                                                             \
                                                                              \
static TGT void SUF##_update(void *stp, int base, unsigned d,                 \
                             unsigned lane0, const uint8_t *m)                \
{                                                                             \
    SUF##_state *st = (SUF##_state *)stp;                                     \
    VT *v = st->v;                                                            \
    VT t[8];                                                                  \
    unsigned j;                                                               \
    if (base == 0) {                                                          \
        t[0] = AE(v[7], XO(v[0], LD(m + 16u * (size_t)lane0)));                \
        t[1] = AE(v[0], v[1]);                                                \
        t[2] = AE(v[1], v[2]);                                                \
        t[3] = AE(v[2], v[3]);                                                \
        t[4] = AE(v[3], XO(v[4], LD(m + 16u * (size_t)d                     \
                                     + 16u * (size_t)lane0)));                 \
        t[5] = AE(v[4], v[5]);                                                \
        t[6] = AE(v[5], v[6]);                                                \
        t[7] = AE(v[6], v[7]);                                                \
    } else {                                                                  \
        t[0] = AE(v[5], XO(v[0], LD(m + 16u * (size_t)lane0)));                \
        t[1] = AE(v[0], v[1]);                                                \
        t[2] = AE(v[1], v[2]);                                                \
        t[3] = AE(v[2], v[3]);                                                \
        t[4] = AE(v[3], v[4]);                                                \
        t[5] = AE(v[4], v[5]);                                                \
        t[6] = v[6];                                                          \
        t[7] = v[7];                                                          \
    }                                                                         \
    for (j = 0u; j < 8u; j++) {                                               \
        v[j] = t[j];                                                          \
    }                                                                         \
}                                                                             \
                                                                              \
static TGT void SUF##_ks(const void *stp, int base, unsigned d,                \
                         unsigned lane0, uint8_t *z)                          \
{                                                                             \
    const SUF##_state *st = (const SUF##_state *)stp;                         \
    if (base == 0) {                                                          \
        ST(z + 16u * (size_t)lane0,                                           \
           XO(XO(st->v[1], st->v[6]), AN(st->v[2], st->v[3])));               \
        ST(z + 16u * (size_t)d + 16u * (size_t)lane0,                         \
           XO(XO(st->v[2], st->v[5]), AN(st->v[6], st->v[7])));               \
    } else {                                                                  \
        ST(z + 16u * (size_t)lane0,                                           \
           XO(XO(XO(st->v[1], st->v[4]), st->v[5]),                           \
              AN(st->v[2], st->v[3])));                                       \
    }                                                                         \
}                                                                             \
                                                                              \
static TGT void SUF##_crypt(void *stp, int base, unsigned d,                  \
                            unsigned lane0, const uint8_t *in, uint8_t *out,  \
                            size_t nblocks, int dec)                          \
{                                                                             \
    SUF##_state *st = (SUF##_state *)stp;                                     \
    VT *v = st->v;                                                            \
    size_t rate = (base == 0) ? 32u * (size_t)d : 16u * (size_t)d;            \
    size_t b;                                                                 \
    for (b = 0u; b < nblocks; b++) {                                          \
        const uint8_t *ib = in + b * rate;                                    \
        uint8_t *ob = out + b * rate;                                         \
        if (base == 0) {                                                      \
            VT z0 = XO(XO(v[1], v[6]), AN(v[2], v[3]));                       \
            VT z1 = XO(XO(v[2], v[5]), AN(v[6], v[7]));                       \
            VT in0 = LD(ib + 16u * (size_t)lane0);                            \
            VT in1 = LD(ib + 16u * (size_t)d + 16u * (size_t)lane0);          \
            VT out0 = XO(in0, z0);                                            \
            VT out1 = XO(in1, z1);                                            \
            VT p0 = dec ? out0 : in0;                                         \
            VT p1 = dec ? out1 : in1;                                         \
            VT n0;                                                            \
            VT n1;                                                            \
            VT t0;                                                            \
            VT t1;                                                            \
            VT t2;                                                            \
            VT t3;                                                            \
            VT t4;                                                            \
            VT t5;                                                            \
            VT t6;                                                            \
            VT t7;                                                            \
            ST(ob + 16u * (size_t)lane0, out0);                               \
            ST(ob + 16u * (size_t)d + 16u * (size_t)lane0, out1);             \
            n0 = XO(p0, v[0]);                                                \
            n1 = XO(p1, v[4]);                                                \
            t0 = AE(v[7], n0);                                                \
            t1 = AE(v[0], v[1]);                                              \
            t2 = AE(v[1], v[2]);                                              \
            t3 = AE(v[2], v[3]);                                              \
            t4 = AE(v[3], n1);                                                \
            t5 = AE(v[4], v[5]);                                              \
            t6 = AE(v[5], v[6]);                                              \
            t7 = AE(v[6], v[7]);                                              \
            v[0] = t0; v[1] = t1; v[2] = t2; v[3] = t3;                       \
            v[4] = t4; v[5] = t5; v[6] = t6; v[7] = t7;                       \
        } else {                                                              \
            VT z = XO(XO(XO(v[1], v[4]), v[5]), AN(v[2], v[3]));              \
            VT in0 = LD(ib + 16u * (size_t)lane0);                            \
            VT out0 = XO(in0, z);                                             \
            VT p = dec ? out0 : in0;                                          \
            VT n0;                                                            \
            VT t0;                                                            \
            VT t1;                                                            \
            VT t2;                                                            \
            VT t3;                                                            \
            VT t4;                                                            \
            VT t5;                                                            \
            ST(ob + 16u * (size_t)lane0, out0);                               \
            n0 = XO(p, v[0]);                                                 \
            t0 = AE(v[5], n0);                                                \
            t1 = AE(v[0], v[1]);                                              \
            t2 = AE(v[1], v[2]);                                              \
            t3 = AE(v[2], v[3]);                                              \
            t4 = AE(v[3], v[4]);                                              \
            t5 = AE(v[4], v[5]);                                              \
            v[0] = t0; v[1] = t1; v[2] = t2;                                  \
            v[3] = t3; v[4] = t4; v[5] = t5;                                  \
        }                                                                     \
    }                                                                         \
}                                                                             \
                                                                              \
static TGT void SUF##_store(const void *stp, unsigned lanes, uint8_t *out)     \
{                                                                             \
    const SUF##_state *st = (const SUF##_state *)stp;                         \
    unsigned j;                                                               \
    (void)lanes;                                                              \
    for (j = 0u; j < 8u; j++) {                                               \
        ST(out + 16u * (size_t)NL * (size_t)j, st->v[j]);                     \
    }                                                                         \
}                                                                             \
                                                                              \
static const aegis_engine SUF = {                                             \
    NL, SUF##_init, SUF##_update, SUF##_ks, SUF##_crypt, SUF##_store          \
}

#  define AEGIS_LD128(p) _mm_loadu_si128((const __m128i *)(const void *)(p))
#  define AEGIS_ST128(p, x) _mm_storeu_si128((__m128i *)(void *)(p), (x))
#  define AEGIS_LD256(p) _mm256_loadu_si256((const __m256i *)(const void *)(p))
#  define AEGIS_ST256(p, x) _mm256_storeu_si256((__m256i *)(void *)(p), (x))
#  define AEGIS_LD512(p) _mm512_loadu_si512((const void *)(p))
#  define AEGIS_ST512(p, x) _mm512_storeu_si512((void *)(p), (x))

AEGIS_DEFINE_SIMD(g_aesni, __m128i, 1u, AEGIS_LD128, AEGIS_ST128,
                  _mm_xor_si128, _mm_and_si128, _mm_aesenc_si128,
                  AEGIS_TARGET("aes,sse4.1"));

AEGIS_DEFINE_SIMD(g_vaes256, __m256i, 2u, AEGIS_LD256, AEGIS_ST256,
                  _mm256_xor_si256, _mm256_and_si256, _mm256_aesenc_epi128,
                  AEGIS_TARGET("avx2,vaes"));

AEGIS_DEFINE_SIMD(g_vaes512, __m512i, 4u, AEGIS_LD512, AEGIS_ST512,
                  _mm512_xor_si512, _mm512_and_si512, _mm512_aesenc_epi128,
                  AEGIS_TARGET("avx512f,avx512vl,avx512bw,vaes"));

#endif /* AEGIS_SIMD */

/* ------------------------------------------------------------------ */
/* Engine selection                                                    */
/* ------------------------------------------------------------------ */

typedef struct aegis_sel {
    const aegis_engine *eng;
    unsigned lanes;   /* lanes per group (== eng->lanes for SIMD engines) */
    unsigned groups;  /* groups needed to cover the algorithm's D        */
} aegis_sel;

/*
 * Every compiled engine is referenced from this table so a verification build
 * that pins one of them does not leave the others as unused static data
 * (-Wunused-const-variable under the project's -Werror warning set).
 */
static const aegis_engine *const g_aegis_engines[] = {
    &g_soft,
#if AEGIS_SIMD
    &g_aesni,
    &g_vaes256,
    &g_vaes512
#endif
};

static void aegis_select(unsigned d, aegis_sel *sel)
{
    sel->eng = &g_soft;
    sel->lanes = d;
    sel->groups = 1u;

    (void)g_aegis_engines;

#if AEGIS_SIMD
#  if AEGIS_FORCE_ENGINE == 4
    if (d == 4u) {
        sel->eng = &g_vaes512;
        sel->lanes = 4u;
        sel->groups = 1u;
    }
#  elif AEGIS_FORCE_ENGINE == 3
    if (d % 2u == 0u) {
        sel->eng = &g_vaes256;
        sel->lanes = 2u;
        sel->groups = d / 2u;
    }
#  elif AEGIS_FORCE_ENGINE == 2
    sel->eng = &g_aesni;
    sel->lanes = 1u;
    sel->groups = d;
#  elif AEGIS_FORCE_ENGINE == 1
    (void)0;
#  else
    if (d == 4u && aead_cpu_has(AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL
                                | AEAD_CPU_AVX512BW | AEAD_CPU_VAES)) {
        sel->eng = &g_vaes512;
        sel->lanes = 4u;
        sel->groups = 1u;
        return;
    }
    if (d % 2u == 0u && aead_cpu_has(AEAD_CPU_AVX2 | AEAD_CPU_VAES)) {
        sel->eng = &g_vaes256;
        sel->lanes = 2u;
        sel->groups = d / 2u;
        return;
    }
    if (aead_cpu_has(AEAD_CPU_AESNI)) {
        sel->eng = &g_aesni;
        sel->lanes = 1u;
        sel->groups = d;
        return;
    }
#  endif
#endif
}

/* ------------------------------------------------------------------ */
/* Message-level driver                                                */
/* ------------------------------------------------------------------ */

/*
 * Absorb the AAD: RFC 10032 3.1 / 4.1 / 5.2 split ZeroPad(ad, R) into R-bit
 * blocks.  ZeroPad adds nothing when the length is already a multiple, so a
 * padded final block exists only when aad_len % rate != 0.
 */
static void aegis_absorb(const aegis_sel *sel, aegis_group *g, int base,
                         unsigned d, const uint8_t *aad, size_t aad_len)
{
    size_t rate = aegis_rate(base, d);
    size_t off = 0u;
    uint8_t pad[128];
    unsigned gi;

    while (aad_len - off >= rate) {
        for (gi = 0u; gi < sel->groups; gi++) {
            sel->eng->update(&g[gi], base, d, gi * sel->lanes, aad + off);
        }
        off += rate;
    }
    if (off < aad_len) {
        memset(pad, 0, sizeof(pad));
        memcpy(pad, aad + off, aad_len - off);
        for (gi = 0u; gi < sel->groups; gi++) {
            sel->eng->update(&g[gi], base, d, gi * sel->lanes, pad);
        }
    }
}

static void aegis_wipe(aegis_group *g, unsigned n)
{
    unsigned i;

    for (i = 0u; i < n; i++) {
        aead_secure_zero(&g[i], sizeof(g[i]));
    }
}

/*
 * Tag computation: RFC 10032 3.9 (128L), 4.9 (256), 5.4.7 (128X), 5.5.7
 * (256X).
 *
 *   u    = LE64(ad_bits) || LE64(msg_bits)
 *   t_i  = V[2,i] ^ u  (128L family) or V[3,i] ^ u (256 family)
 *   Repeat(7, Update(t, t)) for 128L, Repeat(7, Update(t)) for 256
 *   128-bit tag: XOR over i of V[0..6,i] (128L) / V[0..5,i] (256)
 *   256-bit tag: (XOR V[0..3]) || (XOR V[4..7])   for 128L
 *                (XOR V[0..2]) || (XOR V[3..5])   for 256
 */
static void aegis_finalize(const aegis_sel *sel, aegis_group *g, int base,
                           unsigned d, uint64_t ad_bits, uint64_t msg_bits,
                           uint8_t *tag, size_t tag_len)
{
    uint8_t u[16];
    uint8_t block[128];
    uint8_t st[512];
    unsigned gi;
    unsigned r;

    aead_store_le64(u, ad_bits);
    aead_store_le64(u + 8, msg_bits);
    memset(tag, 0, tag_len);

    /*
     * `d` comes from a uint8_t in the parameter descriptor, so the compiler
     * cannot prove it is at most 4 and rejects the writes below as a possible
     * overflow of `block[128]` (32-bit gcc is where this surfaced).  The
     * descriptor table only ever holds 1, 2 or 4, but relying on that silently
     * would turn a future table typo into a stack overwrite.  Clamp explicitly:
     * the guard is free at run time, it documents the invariant, and it lets the
     * compiler see the bound.
     *
     * Worst case with d <= 4, lane0 + lane <= 3 and i <= 15 is
     * 16*4 + 16*3 + 15 = 127, inside block[128].
     */
    if (d > 4u) {
        d = 4u;
    }
    /*
     * Same reasoning for sel->lanes: it comes from the same table (values 1, 2,
     * 4) and bounds lane0 + lane.  A group larger than four lanes would make the
     * writes below exceed block[128], so refuse rather than clamp: a wrong lane
     * count is a programming error, and silently clamping would produce a tag
     * computed over the wrong data.
     */
    if (sel->lanes > 4u) {
        return;
    }

    for (gi = 0u; gi < sel->groups; gi++) {
        unsigned lane0 = gi * sel->lanes;
        unsigned lane;
        unsigned j;
        unsigned i;

        sel->eng->store(&g[gi], sel->lanes, st);

        memset(block, 0, sizeof(block));
        for (lane = 0u; lane < sel->lanes; lane++) {
            const uint8_t *src;

            if (base == 0) {
                src = st + (2u * sel->lanes + lane) * 16u; /* V[2,i] */
            } else {
                src = st + (3u * sel->lanes + lane) * 16u; /* V[3,i] */
            }
            for (i = 0u; i < 16u; i++) {
                uint8_t t = (uint8_t)(src[i] ^ u[i]);

                block[16u * (size_t)(lane0 + lane) + i] = t;
                if (base == 0) {
                    block[16u * (size_t)d + 16u * (size_t)(lane0 + lane) + i] =
                        t;
                }
            }
        }
        for (r = 0u; r < 7u; r++) {
            sel->eng->update(&g[gi], base, d, lane0, block);
        }
        sel->eng->store(&g[gi], sel->lanes, st);

        if (tag_len == 16u) {
            uint8_t sum[16];
            unsigned last = (base == 0) ? 6u : 5u;

            memset(sum, 0, sizeof(sum));
            for (lane = 0u; lane < sel->lanes; lane++) {
                for (j = 0u; j <= last; j++) {
                    const uint8_t *s = st + (j * sel->lanes + lane) * 16u;

                    for (i = 0u; i < 16u; i++) {
                        sum[i] = (uint8_t)(sum[i] ^ s[i]);
                    }
                }
            }
            for (i = 0u; i < 16u; i++) {
                tag[i] = (uint8_t)(tag[i] ^ sum[i]);
            }
        } else {
            uint8_t lo[16];
            uint8_t hi[16];
            unsigned mid = (base == 0) ? 4u : 3u;
            unsigned top = (base == 0) ? 8u : 6u;

            memset(lo, 0, sizeof(lo));
            memset(hi, 0, sizeof(hi));
            for (lane = 0u; lane < sel->lanes; lane++) {
                for (j = 0u; j < top; j++) {
                    const uint8_t *s = st + (j * sel->lanes + lane) * 16u;
                    uint8_t *dst = (j < mid) ? lo : hi;

                    for (i = 0u; i < 16u; i++) {
                        dst[i] = (uint8_t)(dst[i] ^ s[i]);
                    }
                }
            }
            for (i = 0u; i < 16u; i++) {
                tag[i] = (uint8_t)(tag[i] ^ lo[i]);
                tag[16u + i] = (uint8_t)(tag[16u + i] ^ hi[i]);
            }
        }
    }
    aead_secure_zero(block, sizeof(block));
    aead_secure_zero(st, sizeof(st));
    aead_secure_zero(u, sizeof(u));
}

/* ------------------------------------------------------------------ */
/* One-shot seal / open                                                */
/* ------------------------------------------------------------------ */

static aead_status aegis_validate(const aegis_desc *p, int decrypt,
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
    if (nonce == NULL && nonce_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (aad == NULL && aad_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (in == NULL && in_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (key_len != (size_t)p->key_len) {
        return AEAD_ERR_KEY_LEN;
    }
    if (nonce_len != (size_t)p->nonce_len) {
        return AEAD_ERR_NONCE_LEN;
    }
    if (!aegis_tag_ok(tag_len)) {
        return AEAD_ERR_TAG_LEN;
    }
    if (AEAD_LEN_EXCEEDS(aad_len, AEGIS_MAX_LEN) || AEAD_LEN_EXCEEDS(in_len, AEGIS_MAX_LEN)) {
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

static aead_status aegis_crypt(const aegis_desc *p, int decrypt,
                               const uint8_t *key, size_t key_len,
                               const uint8_t *nonce, size_t nonce_len,
                               const uint8_t *aad, size_t aad_len,
                               const uint8_t *in, size_t in_len,
                               uint8_t *out, size_t out_cap,
                               const uint8_t *tag, size_t tag_len)
{
    aegis_sel sel;
    aegis_group groups[4];
    uint8_t expected[32];
    uint8_t block[128];
    size_t rate;
    size_t nblocks;
    size_t rem;
    unsigned gi;
    int base = (int)p->base;
    unsigned d = (unsigned)p->d;
    int verify_only = (out == NULL);
    aead_status st;

    st = aegis_validate(p, decrypt, key, key_len, nonce, nonce_len, aad,
                        aad_len, in, in_len, out, out_cap, tag, tag_len);
    if (st != AEAD_OK) {
        return st;
    }

    aegis_select(d, &sel);
    rate = aegis_rate(base, d);

    for (gi = 0u; gi < sel.groups; gi++) {
        sel.eng->init(&groups[gi], base, d, gi * sel.lanes, key, nonce);
    }

    aegis_absorb(&sel, groups, base, d, aad, aad_len);

    nblocks = in_len / rate;
    rem = in_len % rate;

    if (nblocks != 0u) {
        if (!verify_only) {
            for (gi = 0u; gi < sel.groups; gi++) {
                sel.eng->crypt(&groups[gi], base, d, gi * sel.lanes, in, out,
                               nblocks, decrypt);
            }
        } else {
            /* Verify-only: the state still has to advance exactly as it would
             * while decrypting, but no plaintext may be written.  The
             * keystream is discarded into a bounded scratch block. */
            uint8_t scratch[128];
            size_t b;

            for (b = 0u; b < nblocks; b++) {
                memset(scratch, 0, sizeof(scratch));
                for (gi = 0u; gi < sel.groups; gi++) {
                    sel.eng->crypt(&groups[gi], base, d, gi * sel.lanes,
                                   in + b * rate, scratch, 1u, decrypt);
                }
            }
            aead_secure_zero(scratch, sizeof(scratch));
        }
    }

    if (rem != 0u) {
        uint8_t full[128];

        memset(block, 0, sizeof(block));
        memcpy(block, in + nblocks * rate, rem);
        memset(full, 0, sizeof(full));

        if (!decrypt) {
            /* Encryption: RFC 10032 3.1 feeds ZeroPad(msg, R) through Enc, so
             * the trailing partial block is encrypted as a full zero-padded
             * block and the ciphertext is truncated afterwards. */
            for (gi = 0u; gi < sel.groups; gi++) {
                sel.eng->crypt(&groups[gi], base, d, gi * sel.lanes, block,
                               full, 1u, 0);
            }
            if (!verify_only) {
                memcpy(out + nblocks * rate, full, rem);
            }
        } else {
            /* Decryption: RFC 10032 3.8 / 4.8 / 5.4.6 / 5.5.6 DecPartial.
             * Zero-pad the ciphertext, XOR the keystream, truncate to |cn|,
             * then zero-pad the PLAINTEXT and feed that to Update.  crypt()
             * cannot be reused here because for a partial block the plaintext
             * re-padding differs from the full XOR result beyond |cn|. */
            uint8_t vpad[128];

            for (gi = 0u; gi < sel.groups; gi++) {
                sel.eng->ks(&groups[gi], base, d, gi * sel.lanes, full);
            }
            memset(vpad, 0, sizeof(vpad));
            if (!verify_only) {
                size_t i;

                for (i = 0u; i < rem; i++) {
                    uint8_t pt = (uint8_t)(block[i] ^ full[i]);

                    out[nblocks * rate + i] = pt;
                    vpad[i] = pt;
                }
            } else {
                size_t i;

                for (i = 0u; i < rem; i++) {
                    vpad[i] = (uint8_t)(block[i] ^ full[i]);
                }
            }
            for (gi = 0u; gi < sel.groups; gi++) {
                sel.eng->update(&groups[gi], base, d, gi * sel.lanes, vpad);
            }
            aead_secure_zero(vpad, sizeof(vpad));
        }
        aead_secure_zero(full, sizeof(full));
    }

    aegis_finalize(&sel, groups, base, d, (uint64_t)aad_len * 8u,
                   (uint64_t)in_len * 8u, expected, tag_len);

    aegis_wipe(groups, sel.groups);

    if (decrypt) {
        int bad = aead_tag_equal(tag, expected, tag_len);

        aead_secure_zero(expected, sizeof(expected));
        if (bad != 0) {
            if (!verify_only) {
                aead_secure_zero(out, out_cap);
            }
            return AEAD_ERR_AUTH_FAILED;
        }
    } else {
        memcpy((uint8_t *)(uintptr_t)(const void *)tag, expected, tag_len);
        aead_secure_zero(expected, sizeof(expected));
    }
    aead_secure_zero(block, sizeof(block));
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* Public entry points                                                 */
/* ------------------------------------------------------------------ */

static int aegis_is_alg(aead_extra_alg a)
{
    return a == AEAD_EXTRA_AEGIS128L || a == AEAD_EXTRA_AEGIS256
        || a == AEAD_EXTRA_AEGIS128X2 || a == AEAD_EXTRA_AEGIS128X4
        || a == AEAD_EXTRA_AEGIS256X2 || a == AEAD_EXTRA_AEGIS256X4;
}

size_t aead_extra_key_bytes(aead_extra_alg a)
{
    if (a <= AEAD_EXTRA_NONE || a >= AEAD_EXTRA_COUNT) {
        return 0u;
    }
    if (a == AEAD_EXTRA_XAES_256_GCM) {
        return 32u;
    }
    if (a == AEAD_EXTRA_ASCON_AEAD128) {
        return 16u;
    }
    return (size_t)g_aegis_desc[a].key_len;
}

size_t aead_extra_nonce_bytes(aead_extra_alg a)
{
    if (a <= AEAD_EXTRA_NONE || a >= AEAD_EXTRA_COUNT) {
        return 0u;
    }
    if (a == AEAD_EXTRA_XAES_256_GCM) {
        return 24u;
    }
    if (a == AEAD_EXTRA_ASCON_AEAD128) {
        return 16u;
    }
    return (size_t)g_aegis_desc[a].nonce_len;
}

size_t aead_extra_tag_bytes(aead_extra_alg a)
{
    if (a <= AEAD_EXTRA_NONE || a >= AEAD_EXTRA_COUNT) {
        return 0u;
    }
    /* Every algorithm has a 16-byte tag; the AEGIS variants additionally
     * accept 32 bytes (RFC 10032 3.9). */
    return 16u;
}

const char *aead_extra_name(aead_extra_alg a)
{
    switch (a) {
    case AEAD_EXTRA_AEGIS128L:     return "AEGIS-128L";
    case AEAD_EXTRA_AEGIS256:      return "AEGIS-256";
    case AEAD_EXTRA_AEGIS128X2:    return "AEGIS-128X2";
    case AEAD_EXTRA_AEGIS128X4:    return "AEGIS-128X4";
    case AEAD_EXTRA_AEGIS256X2:    return "AEGIS-256X2";
    case AEAD_EXTRA_AEGIS256X4:    return "AEGIS-256X4";
    case AEAD_EXTRA_XAES_256_GCM:  return "XAES-256-GCM";
    case AEAD_EXTRA_ASCON_AEAD128: return "Ascon-AEAD128";
    default:                       return "unknown algorithm";
    }
}

/* Defined in aead_xaes.c and aead_ascon.c. */
aead_status aead_extra_xaes_seal(const uint8_t *key, size_t key_len,
                                 const uint8_t *nonce, size_t nonce_len,
                                 const uint8_t *aad, size_t aad_len,
                                 const uint8_t *in, size_t in_len,
                                 uint8_t *out, size_t out_cap,
                                 uint8_t *tag, size_t tag_len);
aead_status aead_extra_xaes_open(const uint8_t *key, size_t key_len,
                                 const uint8_t *nonce, size_t nonce_len,
                                 const uint8_t *aad, size_t aad_len,
                                 const uint8_t *in, size_t in_len,
                                 uint8_t *out, size_t out_cap,
                                 const uint8_t *tag, size_t tag_len);
aead_status aead_extra_ascon_seal(const uint8_t *key, size_t key_len,
                                  const uint8_t *nonce, size_t nonce_len,
                                  const uint8_t *aad, size_t aad_len,
                                  const uint8_t *in, size_t in_len,
                                  uint8_t *out, size_t out_cap,
                                  uint8_t *tag, size_t tag_len);
aead_status aead_extra_ascon_open(const uint8_t *key, size_t key_len,
                                  const uint8_t *nonce, size_t nonce_len,
                                  const uint8_t *aad, size_t aad_len,
                                  const uint8_t *in, size_t in_len,
                                  uint8_t *out, size_t out_cap,
                                  const uint8_t *tag, size_t tag_len);

aead_status aead_extra_seal(aead_extra_alg a,
                            const uint8_t *key, size_t key_len,
                            const uint8_t *nonce, size_t nonce_len,
                            const uint8_t *aad, size_t aad_len,
                            const uint8_t *in, size_t in_len,
                            uint8_t *out, size_t out_cap,
                            uint8_t *tag, size_t tag_len)
{
    if (aegis_is_alg(a)) {
        return aegis_crypt(&g_aegis_desc[a], 0, key, key_len, nonce, nonce_len,
                           aad, aad_len, in, in_len, out, out_cap, tag,
                           tag_len);
    }
    if (a == AEAD_EXTRA_XAES_256_GCM) {
        return aead_extra_xaes_seal(key, key_len, nonce, nonce_len, aad,
                                    aad_len, in, in_len, out, out_cap, tag,
                                    tag_len);
    }
    if (a == AEAD_EXTRA_ASCON_AEAD128) {
        return aead_extra_ascon_seal(key, key_len, nonce, nonce_len, aad,
                                     aad_len, in, in_len, out, out_cap, tag,
                                     tag_len);
    }
    return AEAD_ERR_INVALID_ARG;
}

aead_status aead_extra_open(aead_extra_alg a,
                            const uint8_t *key, size_t key_len,
                            const uint8_t *nonce, size_t nonce_len,
                            const uint8_t *aad, size_t aad_len,
                            const uint8_t *in, size_t in_len,
                            uint8_t *out, size_t out_cap,
                            const uint8_t *tag, size_t tag_len)
{
    if (aegis_is_alg(a)) {
        return aegis_crypt(&g_aegis_desc[a], 1, key, key_len, nonce, nonce_len,
                           aad, aad_len, in, in_len, out, out_cap, tag,
                           tag_len);
    }
    if (a == AEAD_EXTRA_XAES_256_GCM) {
        return aead_extra_xaes_open(key, key_len, nonce, nonce_len, aad,
                                    aad_len, in, in_len, out, out_cap, tag,
                                    tag_len);
    }
    if (a == AEAD_EXTRA_ASCON_AEAD128) {
        return aead_extra_ascon_open(key, key_len, nonce, nonce_len, aad,
                                     aad_len, in, in_len, out, out_cap, tag,
                                     tag_len);
    }
    return AEAD_ERR_INVALID_ARG;
}
