/*
 * pq_slhdsa.c -- SLH-DSA (FIPS-205, formerly SPHINCS+) key generation,
 * signing and verification for all twelve approved parameter sets.
 *
 * The implementation follows FIPS-205 Algorithms 1-16 literally:
 *   - WOTS+ (Algorithms 5-7) with w = 16 and len = 2n + 3 for every approved
 *     parameter set (n in {16, 24, 32});
 *   - FORS (Algorithms 10-13) with the LSB-first message-to-indices mapping;
 *   - the hypertree (Algorithms 14-16) with h' = h / d;
 *   - H_msg / PRF / PRF_msg / H / F / T_l with the exact domain separation
 *     of Section 11: SHA-256 / SHA-512 with MGF1 and HMAC for the SHA2 sets,
 *     SHAKE256 for the SHAKE sets;
 *   - the compressed 22-byte address encoding for SHA2 and the full 32-byte
 *     encoding for SHAKE (Section 4.2);
 *   - the pure-SLH-DSA message formatting M' = 0x00 || |ctx| || ctx || M
 *     (Algorithm 20).
 *
 * Only the "simple" thash variant exists in FIPS-205 (robust was removed
 * before the final standard), so there is no compile-time switch for it.
 *
 * The SHA-2 compression functions come from the digest layer's tier-selecting
 * entry points (aead_sha256_compress_hw / aead_sha512_compress_hw), so the
 * SHA-2 parameter sets use SHA-NI / SHA-2 CE / VSX / RVV-Zkn / CPACF when the
 * build and CPU have them, and degrade to the portable kernels otherwise.
 * These are the same kernels aead_sha256() runs; nothing is reimplemented
 * here.  The Keccak sponge comes from pq_keccak.c.
 *
 * Signing is not constant time: the WOTS+/FORS tree traversal and the number
 * of hash calls depend on the secret key.  Verification is constant time with
 * respect to secret material (there is none) and uses aead_ct_memcmp for the
 * final root comparison, so a tampered signature cannot be distinguished from
 * a wrong one by timing.  Every invalid signature returns
 * AEAD_ERR_AUTH_FAILED, never a structural error.
 *
 * Memory: no allocation.  Peak stack use is dominated by the WOTS public key
 * (67 * 32 = 2144 bytes), the FORS root vector (35 * 32 = 1120 bytes) and the
 * SHA-512 stream buffer; measured with -fstack-usage at SLH-DSA-SHA2-256f it
 * stays below 16 KiB per call.
 *
 * All serialisation is byte-oriented (big-endian for every integer field), so
 * the code is endian independent.
 *
 * Copyright waived (CC0-1.0).
 */

#include "../core/aead_soft_internal.h"
#include "../core/aead_digest_internal.h"

#include <aead/aead_pq_slhdsa.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(_WIN32)
#  define WIN32_LEAN_AND_MEAN
#  include <windows.h>
#else
#  include <fcntl.h>
#  include <unistd.h>
#endif

/* ------------------------------------------------------------------ */
/* Parameters (FIPS-205 Table 2)                                       */
/* ------------------------------------------------------------------ */

#define SLH_MAX_N            32u
#define SLH_MAX_WOTS_LEN     67u
#define SLH_MAX_FORS_TREES   35u
#define SLH_MAX_FORS_HEIGHT  14u
#define SLH_MAX_D            22u
#define SLH_MAX_TREE_HEIGHT  14u
#define SLH_MAX_DIGEST       64u
#define SLH_MAX_CTX          255u

typedef struct slh_params {
    unsigned n;                 /* security parameter, bytes             */
    unsigned h;                 /* total hypertree height                */
    unsigned d;                 /* number of layers                      */
    unsigned a;                 /* FORS tree height                      */
    unsigned k;                 /* FORS tree count                       */
    unsigned sha2;              /* 1 = SHA-2 family, 0 = SHAKE256        */
    unsigned sha512;            /* 1 = H_msg/T_l/PRF_msg use SHA-512     */
    size_t   pk_bytes;
    size_t   sk_bytes;
    size_t   sig_bytes;

    /* Derived below by slh_resolve(); never read from the table. */
    unsigned hp;                /* per-layer subtree height h/d          */
    unsigned wots_len;          /* len1 + len2                           */
    unsigned fors_msg_bytes;    /* ceil(k*a/8)                           */
    unsigned tree_bytes;        /* ceil(hp*(d-1)/8)                      */
    unsigned tree_bits;         /* hp*(d-1), the exact mask width        */
    unsigned leaf_bytes;        /* ceil(hp/8)                            */
    unsigned leaf_bits;         /* hp                                    */
    unsigned digest_bytes;      /* fors_msg + tree + leaf                */
    unsigned fors_bytes;        /* k*(a+1)*n                             */
    unsigned wots_bytes;        /* wots_len*n                            */
    unsigned adrs_bytes;        /* 22 for SHA-2, 32 for SHAKE            */
    unsigned off_layer;
    unsigned off_tree;
    unsigned off_type;
    unsigned off_kp;
    unsigned off_chain;
    unsigned off_hash;
    unsigned off_th;
    unsigned off_ti;
} slh_params;

/* Address offsets fixed by FIPS-205 Section 4.2 (the 22-byte compressed
 * encoding for SHA-2 and the 32-byte encoding for SHAKE). */
#define SLH_SHA2_OFF_LAYER   0u
#define SLH_SHA2_OFF_TREE    1u
#define SLH_SHA2_OFF_TYPE    9u
#define SLH_SHA2_OFF_KP      10u
#define SLH_SHA2_OFF_CHAIN   17u
#define SLH_SHA2_OFF_HASH    21u
#define SLH_SHA2_OFF_TH      17u
#define SLH_SHA2_OFF_TI      18u

#define SLH_SHAKE_OFF_LAYER  3u
#define SLH_SHAKE_OFF_TREE   8u
#define SLH_SHAKE_OFF_TYPE   19u
#define SLH_SHAKE_OFF_KP     20u
#define SLH_SHAKE_OFF_CHAIN  27u
#define SLH_SHAKE_OFF_HASH   31u
#define SLH_SHAKE_OFF_TH     27u
#define SLH_SHAKE_OFF_TI     28u

/* Address type constants (FIPS-205 Table 2 / Section 4.2). */
#define SLH_ADRS_WOTS        0u
#define SLH_ADRS_WOTSPK      1u
#define SLH_ADRS_HASHTREE    2u
#define SLH_ADRS_FORSTREE    3u
#define SLH_ADRS_FORSPK      4u
#define SLH_ADRS_WOTSPRF     5u
#define SLH_ADRS_FORSPRF     6u

/* The eleven FIPS-205 Table 2 values that fully determine a parameter set.
 * Everything else (address offsets, byte counts, masks) is derived by
 * slh_resolve(), so the table cannot drift out of sync with the derivation. */
typedef struct slh_core_params {
    unsigned n;
    unsigned h;
    unsigned d;
    unsigned a;
    unsigned k;
    unsigned sha2;
    unsigned sha512;
    size_t   pk_bytes;
    size_t   sk_bytes;
    size_t   sig_bytes;
} slh_core_params;

static const slh_core_params SLH_CORE[AEAD_PQ_SLHDSA_COUNT] = {
    /* index 0: NONE */
    { 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u },
    /* SLH-DSA-SHA2-128s: n=16 h=63 d=7 a=12 k=14 */
    { 16u, 63u,  7u, 12u, 14u, 1u, 0u, 32u,  64u,  7856u },
    /* SLH-DSA-SHA2-128f: n=16 h=66 d=22 a=6 k=33 */
    { 16u, 66u, 22u,  6u, 33u, 1u, 0u, 32u,  64u, 17088u },
    /* SLH-DSA-SHA2-192s: n=24 h=63 d=7 a=14 k=17 */
    { 24u, 63u,  7u, 14u, 17u, 1u, 1u, 48u,  96u, 16224u },
    /* SLH-DSA-SHA2-192f: n=24 h=66 d=22 a=8 k=33 */
    { 24u, 66u, 22u,  8u, 33u, 1u, 1u, 48u,  96u, 35664u },
    /* SLH-DSA-SHA2-256s: n=32 h=64 d=8 a=14 k=22 */
    { 32u, 64u,  8u, 14u, 22u, 1u, 1u, 64u, 128u, 29792u },
    /* SLH-DSA-SHA2-256f: n=32 h=68 d=17 a=9 k=35 */
    { 32u, 68u, 17u,  9u, 35u, 1u, 1u, 64u, 128u, 49856u },
    /* SLH-DSA-SHAKE-128s */
    { 16u, 63u,  7u, 12u, 14u, 0u, 0u, 32u,  64u,  7856u },
    /* SLH-DSA-SHAKE-128f */
    { 16u, 66u, 22u,  6u, 33u, 0u, 0u, 32u,  64u, 17088u },
    /* SLH-DSA-SHAKE-192s */
    { 24u, 63u,  7u, 14u, 17u, 0u, 0u, 48u,  96u, 16224u },
    /* SLH-DSA-SHAKE-192f */
    { 24u, 66u, 22u,  8u, 33u, 0u, 0u, 48u,  96u, 35664u },
    /* SLH-DSA-SHAKE-256s */
    { 32u, 64u,  8u, 14u, 22u, 0u, 0u, 64u, 128u, 29792u },














































































































































































































































































































































































































































        uint8_t digest[32];

        memcpy(s.st, c->seed256, sizeof(s.st));
        s.total = 64u;
        s.fill = 0u;
        memset(s.buf, 0, sizeof(s.buf));
        slh_sha256_update(&s, adrs->b, p->adrs_bytes);
        slh_sha256_update(&s, c->sk_seed, p->n);
        slh_sha256_finish(&s, digest);
        memcpy(out, digest, p->n);
        aead_secure_zero(digest, sizeof(digest));
    } else {
        aead_pq_sponge sp;
        uint8_t outbuf[SLH_MAX_N];

        aead_pq_sponge_init(&sp, 136u, 0x1fu);
        aead_pq_sponge_absorb(&sp, c->pk_seed, p->n);
        aead_pq_sponge_absorb(&sp, adrs->b, p->adrs_bytes);
        aead_pq_sponge_absorb(&sp, c->sk_seed, p->n);
        aead_pq_sponge_finalize(&sp);
        aead_pq_sponge_squeeze(&sp, outbuf, p->n);
        memcpy(out, outbuf, p->n);
        aead_pq_sponge_clear(&sp);
        aead_secure_zero(outbuf, sizeof(outbuf));
    }
}

/* PRF_msg: FIPS-205 Algorithm 4.  HMAC-SHA-2 for the SHA2 sets, SHAKE256 for
 * the SHAKE sets. */
static void slh_prf_msg(const slh_ctx *c, uint8_t *out, const uint8_t *sk_prf,
                        const uint8_t *opt_rand, const uint8_t *ctx,
                        size_t ctx_len, const uint8_t *m, size_t mlen)
{
    const slh_params *p = c->p;
    uint8_t prefix[2];

    prefix[0] = 0x00u;
    prefix[1] = (uint8_t)ctx_len;

    if (p->sha2 != 0u) {
        if (p->sha512 != 0u) {
            slh_sha512 inner;
            uint8_t keyblk[128];
            uint8_t idigest[64];
            unsigned i;

            memset(keyblk, 0, sizeof(keyblk));
            memcpy(keyblk, sk_prf, p->n);
            for (i = 0u; i < 128u; i++) {
                keyblk[i] ^= 0x36u;
            }
            slh_sha512_init(&inner);
            slh_sha512_update(&inner, keyblk, 128u);
            slh_sha512_update(&inner, opt_rand, p->n);
            slh_sha512_update(&inner, prefix, 2u);
            if (ctx_len != 0u) {
                slh_sha512_update(&inner, ctx, ctx_len);
            }
            slh_sha512_update(&inner, m, mlen);
            slh_sha512_finish(&inner, idigest);

            for (i = 0u; i < 128u; i++) {
                keyblk[i] ^= (uint8_t)(0x36u ^ 0x5cu);
            }
            slh_sha512_init(&inner);
            slh_sha512_update(&inner, keyblk, 128u);
            slh_sha512_update(&inner, idigest, 64u);
            slh_sha512_finish(&inner, idigest);
            memcpy(out, idigest, p->n);
            aead_secure_zero(keyblk, sizeof(keyblk));
            aead_secure_zero(idigest, sizeof(idigest));
        } else {
            slh_sha256 inner;
            uint8_t keyblk[64];
            uint8_t idigest[32];
            unsigned i;

            memset(keyblk, 0, sizeof(keyblk));
            memcpy(keyblk, sk_prf, p->n);
            for (i = 0u; i < 64u; i++) {
                keyblk[i] ^= 0x36u;
            }
            slh_sha256_init(&inner);
            slh_sha256_update(&inner, keyblk, 64u);
            slh_sha256_update(&inner, opt_rand, p->n);
            slh_sha256_update(&inner, prefix, 2u);
            if (ctx_len != 0u) {
                slh_sha256_update(&inner, ctx, ctx_len);
            }
            slh_sha256_update(&inner, m, mlen);
            slh_sha256_finish(&inner, idigest);

            for (i = 0u; i < 64u; i++) {
                keyblk[i] ^= (uint8_t)(0x36u ^ 0x5cu);
            }
            slh_sha256_init(&inner);
            slh_sha256_update(&inner, keyblk, 64u);
            slh_sha256_update(&inner, idigest, 32u);
            slh_sha256_finish(&inner, idigest);
            memcpy(out, idigest, p->n);
            aead_secure_zero(keyblk, sizeof(keyblk));
            aead_secure_zero(idigest, sizeof(idigest));
        }
    } else {
        aead_pq_sponge sp;
        uint8_t outbuf[SLH_MAX_N];

        aead_pq_sponge_init(&sp, 136u, 0x1fu);
        aead_pq_sponge_absorb(&sp, sk_prf, p->n);
        aead_pq_sponge_absorb(&sp, opt_rand, p->n);










    }
}

/* H_msg: FIPS-205 Algorithm 5.  Fills `digest` with
 * FORS_MSG_BYTES || TREE_BYTES || LEAF_BYTES bytes. */
static void slh_h_msg(const slh_ctx *c, uint8_t *digest, const uint8_t *r,
                      const uint8_t *pk, const uint8_t *ctx, size_t ctx_len,
                      const uint8_t *m, size_t mlen)
{
    const slh_params *p = c->p;
    uint8_t prefix[2];
    uint8_t dg[SLH_MAX_DIGEST];
    size_t dlen = (size_t)p->digest_bytes;

    prefix[0] = 0x00u;
    prefix[1] = (uint8_t)ctx_len;

    if (p->sha2 != 0u) {
        uint8_t seed[128];
        size_t seed_len;
        uint8_t ctr[4];
        size_t off = 0u;
        uint32_t counter = 0u;

        if (p->sha512 != 0u) {
            slh_sha512 s;

            slh_sha512_init(&s);
            slh_sha512_update(&s, r, p->n);
            slh_sha512_update(&s, pk, 2u * p->n);
            slh_sha512_update(&s, prefix, 2u);
            if (ctx_len != 0u) {
                slh_sha512_update(&s, ctx, ctx_len);
            }
            slh_sha512_update(&s, m, mlen);
            slh_sha512_finish(&s, &seed[2u * p->n]);
            memcpy(seed, r, p->n);
            memcpy(&seed[p->n], pk, p->n);
            seed_len = 2u * (size_t)p->n + 64u;
        } else {
            slh_sha256 s;

            slh_sha256_init(&s);
            slh_sha256_update(&s, r, p->n);
            slh_sha256_update(&s, pk, 2u * p->n);
            slh_sha256_update(&s, prefix, 2u);
            if (ctx_len != 0u) {
                slh_sha256_update(&s, ctx, ctx_len);
            }
            slh_sha256_update(&s, m, mlen);
            slh_sha256_finish(&s, &seed[2u * p->n]);
            memcpy(seed, r, p->n);
            memcpy(&seed[p->n], pk, p->n);
            seed_len = 2u * (size_t)p->n + 32u;
        }

        /* MGF1 with the same SHA-2 variant. */
        while (off < dlen) {
            uint8_t block[64];
            size_t take;

            slh_u32_be(ctr, counter);
            if (p->sha512 != 0u) {
                slh_sha512 s;
                uint8_t tmp[64];

                slh_sha512_init(&s);
                slh_sha512_update(&s, seed, seed_len);
                slh_sha512_update(&s, ctr, 4u);
                slh_sha512_finish(&s, tmp);
                memcpy(block, tmp, 64u);
                aead_secure_zero(tmp, sizeof(tmp));
            } else {
                uint8_t tmp[32];

                slh_sha256 s;

                slh_sha256_init(&s);
                slh_sha256_update(&s, seed, seed_len);
                slh_sha256_update(&s, ctr, 4u);
                slh_sha256_finish(&s, tmp);
                memcpy(block, tmp, 32u);
                aead_secure_zero(tmp, sizeof(tmp));
            }
            take = dlen - off;
            if (take > ((p->sha512 != 0u) ? 64u : 32u)) {
                take = (p->sha512 != 0u) ? 64u : 32u;
            }
            memcpy(&dg[off], block, take);
            off += take;
            counter++;
            aead_secure_zero(block, sizeof(block));
        }
        aead_secure_zero(seed, sizeof(seed));
    } else {
        aead_pq_sponge sp;

        aead_pq_sponge_init(&sp, 136u, 0x1fu);
        aead_pq_sponge_absorb(&sp, r, p->n);
        aead_pq_sponge_absorb(&sp, pk, 2u * p->n);
        aead_pq_sponge_absorb(&sp, prefix, 2u);
        if (ctx_len != 0u) {
            aead_pq_sponge_absorb(&sp, ctx, ctx_len);
        }
        aead_pq_sponge_absorb(&sp, m, mlen);
        aead_pq_sponge_finalize(&sp);
        aead_pq_sponge_squeeze(&sp, dg, dlen);
        aead_pq_sponge_clear(&sp);
    }

    memcpy(digest, dg, dlen);
    aead_secure_zero(dg, sizeof(dg));
}

/* ------------------------------------------------------------------ */
/* WOTS+                                                               */
/* ------------------------------------------------------------------ */

/* base_w: interprets `out_len` base-16 digits, most significant first. */
static void slh_base_w(uint32_t *out, unsigned out_len, const uint8_t *in)
{
    unsigned consumed;
    unsigned inpos = 0u;
    uint32_t total = 0u;
    unsigned bits = 0u;

    for (consumed = 0u; consumed < out_len; consumed++) {
        if (bits == 0u) {
            total = (uint32_t)in[inpos];
            inpos++;
            bits = 8u;
        }
        bits -= 4u;
        out[consumed] = (total >> bits) & 0x0fu;
    }
}

static void slh_chain_lengths(const slh_params *p, uint32_t *lengths,
                              const uint8_t *msg)
{
    unsigned len1 = 2u * p->n;
    unsigned len2 = p->wots_len - len1;
    uint32_t csum = 0u;
    uint8_t csum_bytes[2];
    unsigned i;

    slh_base_w(lengths, len1, msg);
    for (i = 0u; i < len1; i++) {
        csum += 15u - lengths[i];
    }
    csum = csum << ((8u - ((len2 * 4u) % 8u)) % 8u);
    csum_bytes[0] = (uint8_t)(csum >> 8);
    csum_bytes[1] = (uint8_t)csum;
    slh_base_w(lengths + len1, len2, csum_bytes);
}

/* Compute one WOTS chain, optionally emitting the signature node at `step`.
 * `out` receives the value after `steps` further hashes starting at `start`. */
static void slh_gen_chain(const slh_ctx *c, uint8_t *out, const uint8_t *in,
                          unsigned start, unsigned steps, slh_adrs *adrs)
{
    const slh_params *p = c->p;
    unsigned i;

    memcpy(out, in, p->n);
    for (i = start; i < start + steps && i < 16u; i++) {
        slh_set_hash(p, adrs, i);
        slh_thash(c, out, out, 1u, adrs);
    }
}

/* Generate a WOTS+ leaf (public key hash) and, when `sig` is non-NULL and this
 * leaf is the signing leaf, the WOTS+ signature. */
static void slh_wots_leaf(const slh_ctx *c, uint8_t *leaf,
                          const slh_adrs *leaf_addr_in,
                          const slh_adrs *pk_addr_in, uint32_t leaf_idx,
                          const uint32_t *steps, uint8_t *sig,
                          int want_sig)
{
    const slh_params *p = c->p;
    uint8_t pk_buf[SLH_MAX_WOTS_LEN * SLH_MAX_N];
    slh_adrs addr = *leaf_addr_in;
    slh_adrs pk_addr = *pk_addr_in;
    unsigned i;
    unsigned k;

    slh_set_keypair(p, &addr, leaf_idx);
    slh_set_keypair(p, &pk_addr, leaf_idx);
    for (i = 0u; i < p->wots_len; i++) {
        uint8_t *buf = &pk_buf[(size_t)i * p->n];

        slh_set_chain(p, &addr, i);
        slh_set_hash(p, &addr, 0u);
        slh_set_type(p, &addr, SLH_ADRS_WOTSPRF);
        slh_prf(c, buf, &addr);
        slh_set_type(p, &addr, SLH_ADRS_WOTS);

        for (k = 0u;; k++) {
            if (want_sig != 0 && steps != NULL && k == steps[i]) {
                memcpy(&sig[(size_t)i * p->n], buf, p->n);
            }
            if (k == 15u) {
                break;
            }
            slh_set_hash(p, &addr, k);
            slh_thash(c, buf, buf, 1u, &addr);
        }
    }
    slh_thash(c, leaf, pk_buf, p->wots_len, &pk_addr);
    aead_secure_zero(pk_buf, sizeof(pk_buf));
}

/* WOTS+ public key from signature (FIPS-205 Algorithm 7). */
static void slh_wots_pk_from_sig(const slh_ctx *c, uint8_t *pk,
                                 const uint8_t *sig, const uint8_t *msg,
                                 slh_adrs *adrs)
{
    const slh_params *p = c->p;
    uint32_t lengths[SLH_MAX_WOTS_LEN];
    unsigned i;

    slh_chain_lengths(p, lengths, msg);
    for (i = 0u; i < p->wots_len; i++) {
        slh_set_chain(p, adrs, i);
        slh_gen_chain(c, &pk[(size_t)i * p->n], &sig[(size_t)i * p->n],
                      lengths[i], 15u - lengths[i], adrs);
    }
}

/* ------------------------------------------------------------------ */
/* Tree hashing                                                        */
/* ------------------------------------------------------------------ */

typedef void (*slh_leaf_fn)(uint8_t *out, const slh_ctx *c, uint32_t idx,
                            void *info);

/* Merkle treehash over 2^height leaves (SPHINCS+ treehashx1 semantics): the
 * root is written to `root`, and for each level h the sibling of the target
 * leaf is written to auth_path[h*n]. */
static void slh_treehash(uint8_t *root, uint8_t *auth_path, const slh_ctx *c,
                         uint32_t leaf_idx, uint32_t idx_offset,
                         unsigned height, slh_leaf_fn gen_leaf, void *info,
                         slh_adrs *tree_addr)
{
    const slh_params *p = c->p;
    uint8_t stack[SLH_MAX_TREE_HEIGHT * SLH_MAX_N];
    uint8_t current[2u * SLH_MAX_N];
    uint32_t max_idx = (uint32_t)((1u << height) - 1u);
    uint32_t idx;

    for (idx = 0u;; idx++) {
        uint32_t internal_idx_offset = idx_offset;
        uint32_t internal_idx = idx;
        uint32_t internal_leaf = leaf_idx;
        unsigned h;

        gen_leaf(&current[p->n], c, idx + idx_offset, info);

        for (h = 0u;; h++, internal_idx >>= 1, internal_leaf >>= 1) {
            if (h == height) {
                memcpy(root, &current[p->n], p->n);
                aead_secure_zero(stack, sizeof(stack));
                aead_secure_zero(current, sizeof(current));
                return;
            }
            if ((internal_idx ^ internal_leaf) == 0x01u) {
                memcpy(&auth_path[(size_t)h * p->n], &current[p->n], p->n);
            }
            if ((internal_idx & 1u) == 0u && idx < max_idx) {
                break;
            }

            internal_idx_offset >>= 1;
            slh_set_tree_height(p, tree_addr, h + 1u);
            slh_set_tree_index(p, tree_addr,
                               internal_idx / 2u + internal_idx_offset);
            memcpy(&current[0], &stack[(size_t)h * p->n], p->n);
            slh_thash(c, &current[p->n], &current[0], 2u, tree_addr);
        }
        memcpy(&stack[(size_t)h * p->n], &current[p->n], p->n);
    }
}

/* compute_root (SPHINCS+ utils.c): fold `leaf` up the authentication path. */
static void slh_compute_root(const slh_ctx *c, uint8_t *root,
                             const uint8_t *leaf, uint32_t leaf_idx,
                             uint32_t idx_offset, const uint8_t *auth_path,
                             unsigned tree_height, slh_adrs *addr)
{
    const slh_params *p = c->p;
    uint8_t buffer[2u * SLH_MAX_N];
    unsigned i;

    if ((leaf_idx & 1u) != 0u) {
        memcpy(&buffer[p->n], leaf, p->n);
        memcpy(&buffer[0], auth_path, p->n);
    } else {
        memcpy(&buffer[0], leaf, p->n);
        memcpy(&buffer[p->n], auth_path, p->n);
    }
    auth_path += p->n;

    for (i = 0u; i + 1u < tree_height; i++) {
        leaf_idx >>= 1;
        idx_offset >>= 1;
        slh_set_tree_height(p, addr, i + 1u);
        slh_set_tree_index(p, addr, leaf_idx + idx_offset);

        if ((leaf_idx & 1u) != 0u) {
            slh_thash(c, &buffer[p->n], &buffer[0], 2u, addr);
            memcpy(&buffer[0], auth_path, p->n);
        } else {
            slh_thash(c, &buffer[0], &buffer[0], 2u, addr);
            memcpy(&buffer[p->n], auth_path, p->n);
        }
        auth_path += p->n;
    }

    leaf_idx >>= 1;
    idx_offset >>= 1;










typedef struct slh_fors_info {
    slh_adrs leaf_addr;
} slh_fors_info;

static void slh_fors_leaf(uint8_t *out, const slh_ctx *c, uint32_t idx,
                          void *info)
{
    const slh_params *p = c->p;
    slh_fors_info *fi = (slh_fors_info *)info;
    slh_adrs addr = fi->leaf_addr;

    slh_set_tree_index(p, &addr, idx);
    slh_set_type(p, &addr, SLH_ADRS_FORSPRF);
    slh_prf(c, out, &addr);
    slh_set_type(p, &addr, SLH_ADRS_FORSTREE);
    slh_thash(c, out, out, 1u, &addr);
}

/*
 * FIPS-205 Algorithm 10 (message_to_indices): the bit stream is consumed most
 * significant bit first inside every byte, and each a-bit index is assembled
 * most significant bit first.  Getting either direction wrong still produces
 * a self-consistent implementation that verifies its own signatures, which is
 * exactly why the KAT (and not a round trip) is the discriminator here.
 */
static void slh_message_to_indices(const slh_params *p, uint32_t *indices,
                                   const uint8_t *m)
{
    unsigned i;
    unsigned j;
    unsigned offset = 0u;

    for (i = 0u; i < p->k; i++) {
        uint32_t v = 0u;

        for (j = 0u; j < p->a; j++) {
            uint32_t bit = (uint32_t)(m[offset >> 3] >> (7u - (offset & 7u))) & 1u;

            v = (v << 1) | bit;
            offset++;
        }
        indices[i] = v;
    }
}

/* FORS sign (FIPS-205 Algorithm 11). */
static void slh_fors_sign(const slh_ctx *c, uint8_t *sig, uint8_t *pk,
                          const uint8_t *m, const slh_adrs *fors_addr)
{
    const slh_params *p = c->p;
    uint32_t indices[SLH_MAX_FORS_TREES];
    uint8_t roots[SLH_MAX_FORS_TREES * SLH_MAX_N];
    slh_adrs tree_addr;
    slh_adrs pk_addr;
    slh_fors_info info;
    unsigned i;

    slh_adrs_zero(&tree_addr);
    slh_copy_keypair(p, &tree_addr, fors_addr);
    slh_adrs_zero(&info.leaf_addr);
    slh_copy_keypair(p, &info.leaf_addr, fors_addr);

    slh_adrs_zero(&pk_addr);
    slh_copy_keypair(p, &pk_addr, fors_addr);
    slh_set_type(p, &pk_addr, SLH_ADRS_FORSPK);

    slh_message_to_indices(p, indices, m);

    for (i = 0u; i < p->k; i++) {
        uint32_t idx_offset = i * (1u << p->a);

        slh_set_tree_height(p, &tree_addr, 0u);
        slh_set_tree_index(p, &tree_addr, indices[i] + idx_offset);
        slh_set_type(p, &tree_addr, SLH_ADRS_FORSPRF);

        slh_prf(c, sig, &tree_addr);
        slh_set_type(p, &tree_addr, SLH_ADRS_FORSTREE);
        sig += p->n;

        slh_treehash(&roots[(size_t)i * p->n], sig, c, indices[i],
                     idx_offset, p->a, slh_fors_leaf, &info, &tree_addr);
        sig += (size_t)p->a * p->n;
    }

    slh_thash(c, pk, roots, p->k, &pk_addr);
    aead_secure_zero(roots, sizeof(roots));
    aead_secure_zero(&info, sizeof(info));
}

/* FORS public key from signature (FIPS-205 Algorithm 13). */
static void slh_fors_pk_from_sig(const slh_ctx *c, uint8_t *pk,
                                 const uint8_t *sig, const uint8_t *m,
                                 const slh_adrs *fors_addr)
{
    const slh_params *p = c->p;
    uint32_t indices[SLH_MAX_FORS_TREES];
    uint8_t roots[SLH_MAX_FORS_TREES * SLH_MAX_N];
    uint8_t leaf[SLH_MAX_N];
    slh_adrs tree_addr;
    slh_adrs pk_addr;
    unsigned i;

    slh_adrs_zero(&tree_addr);
    slh_copy_keypair(p, &tree_addr, fors_addr);
    slh_set_type(p, &tree_addr, SLH_ADRS_FORSTREE);

    slh_adrs_zero(&pk_addr);
    slh_copy_keypair(p, &pk_addr, fors_addr);
    slh_set_type(p, &pk_addr, SLH_ADRS_FORSPK);

    slh_message_to_indices(p, indices, m);

    for (i = 0u; i < p->k; i++) {
        uint32_t idx_offset = i * (1u << p->a);

        slh_set_tree_height(p, &tree_addr, 0u);
        slh_set_tree_index(p, &tree_addr, indices[i] + idx_offset);

        slh_thash(c, leaf, sig, 1u, &tree_addr);
        sig += p->n;

        slh_compute_root(c, &roots[(size_t)i * p->n], leaf, indices[i],
                         idx_offset, sig, p->a, &tree_addr);
        sig += (size_t)p->a * p->n;
    }

    slh_thash(c, pk, roots, p->k, &pk_addr);
    aead_secure_zero(roots, sizeof(roots));
    aead_secure_zero(leaf, sizeof(leaf));
}

/* ------------------------------------------------------------------ */
/* Hypertree                                                           */
/* ------------------------------------------------------------------ */

typedef struct slh_wots_info {
    slh_adrs leaf_addr;
    slh_adrs pk_addr;
    const uint32_t *steps;
    uint8_t *sig;
    uint32_t sign_leaf;
} slh_wots_info;

static void slh_wots_tree_leaf(uint8_t *out, const slh_ctx *c, uint32_t idx,
                               void *info)
{
    slh_wots_info *wi = (slh_wots_info *)info;
    int want_sig = (idx == wi->sign_leaf) ? 1 : 0;

    slh_wots_leaf(c, out, &wi->leaf_addr, &wi->pk_addr, idx, wi->steps,


















































/* ------------------------------------------------------------------ */

static void slh_keygen(const slh_params *p, const uint8_t *sk_seed,
                       const uint8_t *sk_prf, const uint8_t *pk_seed,
                       uint8_t *pk, uint8_t *sk)
{
    slh_ctx c;

    memcpy(sk, sk_seed, p->n);
    memcpy(&sk[p->n], sk_prf, p->n);
    memcpy(&sk[2u * p->n], pk_seed, p->n);

    memcpy(pk, pk_seed, p->n);
    slh_ctx_init(&c, p, pk_seed, sk_seed);
    slh_merkle_gen_root(&c, &sk[3u * p->n]);
    memcpy(&pk[p->n], &sk[3u * p->n], p->n);
    slh_ctx_clear(&c);
}

static void slh_sign(const slh_params *p, const uint8_t *sk,
                     const uint8_t *msg, size_t msg_len, const uint8_t *ctx,
                     size_t ctx_len, const uint8_t *opt_rand, uint8_t *sig)
{
    const uint8_t *sk_seed = sk;
    const uint8_t *sk_prf = &sk[p->n];
    const uint8_t *pk_seed = &sk[2u * p->n];
    const uint8_t *pk = &sk[2u * p->n];
    uint8_t mhash[SLH_MAX_DIGEST];
    uint8_t root[SLH_MAX_N];
    slh_ctx c;
    slh_adrs wots_addr;
    slh_adrs tree_addr;
    uint64_t tree;
    uint32_t idx_leaf;
    unsigned i;
    uint8_t *out = sig;

    slh_ctx_init(&c, p, pk_seed, sk_seed);
    slh_adrs_zero(&wots_addr);
    slh_adrs_zero(&tree_addr);
    slh_set_type(p, &wots_addr, SLH_ADRS_WOTS);
    slh_set_type(p, &tree_addr, SLH_ADRS_HASHTREE);

    slh_prf_msg(&c, out, sk_prf, opt_rand, ctx, ctx_len, msg, msg_len);
    slh_h_msg(&c, mhash, out, pk, ctx, ctx_len, msg, msg_len);
    out += p->n;

    tree = slh_bytes_to_u64(&mhash[p->fors_msg_bytes], p->tree_bytes);
    tree = slh_mask64(tree, p->tree_bits);
    idx_leaf = (uint32_t)slh_bytes_to_u64(
        &mhash[p->fors_msg_bytes + p->tree_bytes], p->leaf_bytes);
    idx_leaf = slh_mask32(idx_leaf, p->leaf_bits);

    slh_set_tree(p, &wots_addr, tree);
    slh_set_keypair(p, &wots_addr, idx_leaf);

    slh_fors_sign(&c, out, root, mhash, &wots_addr);
    out += p->fors_bytes;

    for (i = 0u; i < p->d; i++) {
        slh_set_layer(p, &tree_addr, i);
        slh_set_tree(p, &tree_addr, tree);
        slh_copy_subtree(p, &wots_addr, &tree_addr);
        slh_set_keypair(p, &wots_addr, idx_leaf);

        slh_merkle_sign(&c, out, root, &wots_addr, &tree_addr, idx_leaf);
        out += p->wots_bytes + (size_t)p->hp * p->n;

        idx_leaf = (uint32_t)(tree & ((UINT64_C(1) << p->hp) - 1u));
        tree >>= p->hp;
    }

    aead_secure_zero(mhash, sizeof(mhash));
    aead_secure_zero(root, sizeof(root));
    slh_ctx_clear(&c);
}

static int slh_verify(const slh_params *p, const uint8_t *pk,
                      const uint8_t *msg, size_t msg_len, const uint8_t *ctx,
                      size_t ctx_len, const uint8_t *sig)
{
    const uint8_t *pk_seed = pk;
    const uint8_t *pk_root = &pk[p->n];
    const uint8_t *r = sig;
    uint8_t mhash[SLH_MAX_DIGEST];
    uint8_t wots_pk[SLH_MAX_WOTS_LEN * SLH_MAX_N];
    uint8_t root[SLH_MAX_N];
    uint8_t leaf[SLH_MAX_N];
    slh_ctx c;
    slh_adrs wots_addr;
    slh_adrs tree_addr;
    slh_adrs wots_pk_addr;
    uint64_t tree;
    uint32_t idx_leaf;
    unsigned i;
    const uint8_t *in = &sig[p->n];
    int ok;

    slh_ctx_init(&c, p, pk_seed, NULL);
    slh_adrs_zero(&wots_addr);
    slh_adrs_zero(&tree_addr);
    slh_adrs_zero(&wots_pk_addr);
    slh_set_type(p, &wots_addr, SLH_ADRS_WOTS);
    slh_set_type(p, &tree_addr, SLH_ADRS_HASHTREE);
    slh_set_type(p, &wots_pk_addr, SLH_ADRS_WOTSPK);

    slh_h_msg(&c, mhash, r, pk, ctx, ctx_len, msg, msg_len);

    tree = slh_bytes_to_u64(&mhash[p->fors_msg_bytes], p->tree_bytes);
    tree = slh_mask64(tree, p->tree_bits);
    idx_leaf = (uint32_t)slh_bytes_to_u64(
        &mhash[p->fors_msg_bytes + p->tree_bytes], p->leaf_bytes);
    idx_leaf = slh_mask32(idx_leaf, p->leaf_bits);

    slh_set_tree(p, &wots_addr, tree);
    slh_set_keypair(p, &wots_addr, idx_leaf);

    slh_fors_pk_from_sig(&c, root, in, mhash, &wots_addr);
    in += p->fors_bytes;

    for (i = 0u; i < p->d; i++) {
        slh_set_layer(p, &tree_addr, i);
        slh_set_tree(p, &tree_addr, tree);
        slh_copy_subtree(p, &wots_addr, &tree_addr);
        slh_set_keypair(p, &wots_addr, idx_leaf);
        slh_copy_keypair(p, &wots_pk_addr, &wots_addr);

        slh_wots_pk_from_sig(&c, wots_pk, in, root, &wots_addr);
        in += p->wots_bytes;

