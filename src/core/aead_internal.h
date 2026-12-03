/*
 * aead_internal.h -- private definitions shared by every translation unit.
 *
 * NOT installed, NOT included by any public header, and NOT part of the ABI.
 * The public contract lives in the aead/ include directory; this file only
 * encodes the layout behind the opaque `uint8_t opaque[N]` blobs so that
 * multiple .c files agree.
 *
 * Rules for this file:
 *   - Only fixed-width scalars and byte arrays (no size_t, no pointers, no
 *     enums) inside anything that lives in a public context, so the layout is
 *     identical on ILP32 / LP64 / LLP64.
 *   - Every offset here is asserted against the public size macro by
 *     AEAD_STATIC_ASSERT(offsetof(...)) blocks in the mode sources that
 *     consume these layouts (src/modes/aead_chacha20.c and siblings).
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_INTERNAL_H
#define AEAD_INTERNAL_H

#include <aead/aead.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Context header (first 16 bytes of every public context)             */
/* ------------------------------------------------------------------ */

/*
 * magic identifies the context kind so aead_ctx_kind_of() / aead_ctx_state()
 * can reject a mismatched pointer instead of reading garbage.  The value is
 * ASCII "AEAD" in the low bytes plus the kind, chosen so a zero-filled or
 * uninitialised context never matches.
 */
#define AEAD_HDR_MAGIC_BASE 0x41454144u /* "AEAD" little endian */

typedef struct aead_hdr {
    uint32_t magic;      /* AEAD_HDR_MAGIC_BASE ^ kind                   */
    uint8_t  abi;        /* AEAD_ABI_VERSION                             */
    uint8_t  kind;       /* aead_ctx_kind                                */
    uint8_t  state;      /* aead_state                                   */
    uint8_t  flags;      /* latched AEAD_FLAG_* (low 8 bits)             */
    uint8_t  cipher;     /* aead_cipher                                  */
    uint8_t  backend;    /* aead_backend                                 */
    uint8_t  rounds;     /* AES 10/12/14, SM4 32, else 0                 */
    uint8_t  key_len;    /* key length in bytes, 0 when not applicable   */
    uint32_t reserved;   /* zero                                         */
} aead_hdr;

AEAD_STATIC_ASSERT(sizeof(aead_hdr) == 16u, hdr_is_16);

/* ------------------------------------------------------------------ */
/* Key schedule storage                                               */
/* ------------------------------------------------------------------ */

/* Offsets inside aead_key.opaque, from the public header's layout table. */
#define AEAD_KEY_OFF_HDR    0u
#define AEAD_KEY_OFF_RK     16u
#define AEAD_KEY_OFF_H      256u
#define AEAD_KEY_OFF_LSTAR  272u
#define AEAD_KEY_OFF_LDOL    288u
#define AEAD_KEY_OFF_CMAC_K1 304u
#define AEAD_KEY_OFF_CMAC_K2 320u

AEAD_STATIC_ASSERT(AEAD_KEY_OFF_RK + AEAD_AES_RK_BYTES == AEAD_KEY_OFF_H, rk_ends_at_h);
AEAD_STATIC_ASSERT(AEAD_KEY_OFF_CMAC_K2 + 16u <= AEAD_KEY_BYTES, cmac_fits);
AEAD_STATIC_ASSERT(AEAD_SM4_RK_BYTES <= AEAD_AES_RK_BYTES, sm4_rk_fits);

/* Round-key area, interpreted per cipher. */
#define AEAD_KEY_RK(key_ctx) ((uint8_t *)(key_ctx)->opaque + AEAD_KEY_OFF_RK)
#define AEAD_KEY_H(key_ctx)  ((uint8_t *)(key_ctx)->opaque + AEAD_KEY_OFF_H)

/* The header of a key context is the same 16-byte struct. */
#define AEAD_KEY_HDR(key_ctx) ((aead_hdr *)(void *)(key_ctx)->opaque)

/* ------------------------------------------------------------------ */
/* Context header accessors                                           */
/* ------------------------------------------------------------------ */

#define AEAD_HDR_OF(ctx) ((aead_hdr *)(void *)(ctx))

/* Fill a context header: magic/kind, ABI version, algorithm ids and lengths. */
AEAD_INLINE void aead_hdr_init(void *ctx, aead_ctx_kind kind,
                                      aead_cipher cipher, aead_backend backend,
                                      uint8_t rounds, uint8_t key_len,
                                      uint8_t flags) {
    aead_hdr *h = AEAD_HDR_OF(ctx);
    h->magic    = AEAD_HDR_MAGIC_BASE ^ (uint32_t)kind;
    h->abi      = (uint8_t)AEAD_ABI_VERSION;
    h->kind     = (uint8_t)kind;
    h->state    = (uint8_t)AEAD_STATE_READY;
    h->flags    = flags;
    h->cipher   = (uint8_t)cipher;
    h->backend  = (uint8_t)backend;
    h->rounds   = rounds;
    h->key_len  = key_len;
    h->reserved = 0u;
}

/* Validate a context header against its expected kind; NULL is invalid. */
AEAD_INLINE int aead_hdr_valid(const void *ctx, aead_ctx_kind kind) {
    const aead_hdr *h;
    if (ctx == NULL) {
        return 0;
    }
    h = (const aead_hdr *)ctx;
    return h->magic == (AEAD_HDR_MAGIC_BASE ^ (uint32_t)kind)
        && h->abi == (uint8_t)AEAD_ABI_VERSION
        && h->kind == (uint8_t)kind;
}

/* ------------------------------------------------------------------ */
/* Endian helpers (explicit; never rely on host order)                */
/* ------------------------------------------------------------------ */

AEAD_INLINE uint32_t aead_load_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16)
         | ((uint32_t)p[2] << 8)  | (uint32_t)p[3];
}

AEAD_INLINE uint64_t aead_load_be64(const uint8_t *p) {
    return ((uint64_t)aead_load_be32(p) << 32) | (uint64_t)aead_load_be32(p + 4);
}

AEAD_INLINE uint32_t aead_load_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

AEAD_INLINE uint64_t aead_load_le64(const uint8_t *p) {
    return (uint64_t)aead_load_le32(p) | ((uint64_t)aead_load_le32(p + 4) << 32);
}

/*
 * "Does a size_t length exceed this spec limit?"
 *
 * The AEAD length limits in this library are all 2^36 or 2^61 (SP 800-38D,
 * RFC 10032, SP 800-232), which are larger than SIZE_MAX on a 32-bit target.
 * Writing the check as `(uint64_t)len > LIMIT` is CORRECT on every target, but
 * on 32-bit gcc proves the comparison always false and rejects it under
 * -Werror=type-limits -- which blocks the entire ARM32 build for a check that
 * cannot fire.
 *
 * This macro says what is meant: the comparison only has to be emitted when a
 * size_t could actually reach the limit.  It is a compile-time constant, so
 * there is no run-time cost, and the semantics are unchanged: when a size_t
 * cannot exceed the limit the check is vacuously true and the caller proceeds.
 */
#if defined(__SIZEOF_SIZE_T__) && (__SIZEOF_SIZE_T__ >= 8)
#  define AEAD_LEN_EXCEEDS(len, limit)  ((uint64_t)(len) > (uint64_t)(limit))
#else
/*
 * On a 32-bit target a size_t cannot reach any of these limits, so the answer
 * is always "no".  The operands are still mentioned through (void) casts so a
 * caller that uses this as the ONLY use of a parameter does not get an
 * unused-parameter error under -Werror.  No comparison is emitted, which is
 * what keeps -Wtype-limits quiet.
 */
#  define AEAD_LEN_EXCEEDS(len, limit) \
    ((void)(len), (void)(limit), 0)
#endif

/* Big-endian load/store helpers (explicit; never rely on host order). */
AEAD_INLINE void aead_store_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);  p[3] = (uint8_t)v;
}

AEAD_INLINE void aead_store_be64(uint8_t *p, uint64_t v) {
    aead_store_be32(p, (uint32_t)(v >> 32));
    aead_store_be32(p + 4, (uint32_t)v);
}

AEAD_INLINE void aead_store_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;         p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

AEAD_INLINE void aead_store_le64(uint8_t *p, uint64_t v) {
    aead_store_le32(p, (uint32_t)v);
    aead_store_le32(p + 4, (uint32_t)(v >> 32));
}

/* Increment a 32-bit big-endian counter at p[0..3]; returns 1 on wrap to 0. */
AEAD_INLINE int aead_inc_be32(uint8_t *p) {
    uint32_t v = aead_load_be32(p) + 1u;
    aead_store_be32(p, v);
    return v == 0u;
}

/* Increment a 64-bit big-endian counter at p[0..7]; returns 1 on wrap to 0. */
AEAD_INLINE int aead_inc_be64(uint8_t *p) {
    uint64_t v = aead_load_be64(p) + 1u;
    aead_store_be64(p, v);
    return v == 0u;
}

/* ------------------------------------------------------------------ */
/* Constant-time helpers                                              */
/* ------------------------------------------------------------------ */

/* 1 when v == 0, else 0.  No branch, no table. */
AEAD_INLINE uint32_t aead_ct_is_zero_u32(uint32_t v) {
    /* (v | -v) has its sign bit set for every non-zero v, so the shift yields
     * 1 exactly when v != 0.  Subtracting 1 instead -- (v - 1) >> 31 -- only
     * looks right while v <= 0x80000000: from 0x80000001 upward the borrow
     * keeps bit 31 set and the helper reported "zero" for three quarters of
     * the uint32 domain. */
    return (uint32_t)(((v | (0u - v)) >> 31) ^ 1u);
}

/* 0xFF when a == b, else 0x00. */
AEAD_INLINE uint8_t aead_ct_eq_u8(uint8_t a, uint8_t b) {
    uint32_t v = (uint32_t)(a ^ b);
    return (uint8_t)(0u - aead_ct_is_zero_u32(v));
}

/* ------------------------------------------------------------------ */
/* Backend kernel table                                               */
/* ------------------------------------------------------------------ */

/*
 * Every backend provides this table.  The dispatcher publishes exactly one
 * of these per cipher, once, with a release store; readers use an acquire
 * load.  A NULL member means "not provided by this backend"; the dispatcher
 * must fall back to the next-lower backend rather than call it.
 *
 * The functions take explicit lengths and never allocate.  `key` points at
 * the round-key area of an aead_key (AEAD_KEY_RK).  `rounds` is 10/12/14 for
 * AES, 32 for SM4.
 */
typedef void (*aead_aes_encrypt_block_fn)(uint8_t out[16], const uint8_t in[16],
                                          const uint8_t *rk, unsigned rounds);
typedef void (*aead_aes_decrypt_block_fn)(uint8_t out[16], const uint8_t in[16],
                                          const uint8_t *rk, unsigned rounds);
typedef void (*aead_aes_ctr_fn)(uint8_t *out, const uint8_t *in, size_t len,
                                uint8_t ctr[16], const uint8_t *rk,
                                unsigned rounds);
typedef void (*aead_aes_cbc_encrypt_fn)(uint8_t *out, const uint8_t *in,
                                        size_t len, uint8_t iv[16],
                                        const uint8_t *rk, unsigned rounds);
typedef void (*aead_aes_cbc_decrypt_fn)(uint8_t *out, const uint8_t *in,
                                        size_t len, uint8_t iv[16],
                                        const uint8_t *rk, unsigned rounds);
typedef void (*aead_sm4_encrypt_block_fn)(uint8_t out[16], const uint8_t in[16],
                                          const uint8_t *rk);
typedef void (*aead_sm4_decrypt_block_fn)(uint8_t out[16], const uint8_t in[16],
                                          const uint8_t *rk);
typedef void (*aead_sm4_ctr_fn)(uint8_t *out, const uint8_t *in, size_t len,
                                uint8_t ctr[16], const uint8_t *rk);

/* GHASH over len bytes (multiple of 16), continuing from `acc[16]`. */
typedef void (*aead_ghash_fn)(uint8_t acc[16], const uint8_t *h,
                              const uint8_t *data, size_t len);

/*
 * ChaCha20 keystream XOR (RFC 8439, IETF 32-bit counter / 96-bit nonce).
 * `in` and `out` may be equal.  Appended to the ops table so a backend with a
 * vectorised ChaCha20 can be reached at all: before this slot existed
 * src/aead/aead_ccp.c called aead_chacha20_xor() directly, which pinned
 * ChaCha20-Poly1305 to the portable kernel on every architecture.
 */
typedef void (*aead_chacha20_xor_fn)(uint8_t *out, const uint8_t *in,
                                     size_t len, const uint8_t key[32],
                                     const uint8_t nonce[12], uint32_t counter);

/*
 * Poly1305 one-shot over `msg` (may be NULL when len == 0).  Appended for the
 * same reason as the ChaCha20 slot.
 */
typedef void (*aead_poly1305_fn)(uint8_t tag[16], const uint8_t key[32],
                                 const uint8_t *msg, size_t len);

/*
 * Fused AES-GCM bulk transform.  Appended so a backend can interleave the AES
 * rounds with the GHASH reduction instead of running CTR and GHASH as two
 * separate passes over the buffer, which is why GCM was slower than OpenSSL.
 *
 * Contract:
 *   - `len` is a multiple of 256 (the fused group size).  The caller keeps any
 *     remainder for the separate CTR and GHASH kernels, so this function never
 *     sees a partial block or a partial group.
 *   - `ctr` is the counter block for the first block and is advanced in place.
 *   - `acc` is the running GHASH state in plain byte order, updated in place.
 *   - GHASH consumes the ciphertext, so `in == out` is safe in both directions.
 *   - The caller has already proved the low-32-bit counter cannot wrap inside
 *     the call (SP 800-38D inc32).
 * A NULL slot means the backend has no fused kernel; the caller then runs CTR
 * and GHASH separately.
 */
typedef void (*aead_gcm_fused_fn)(uint8_t *out, const uint8_t *in, size_t len,
                                  uint8_t ctr[16], const uint8_t *rk,
                                  unsigned rounds, int decrypt,
                                  uint8_t acc[16], const uint8_t *h);

/*
 * Bulk AES-XTS over whole blocks.
 *
 * XTS is embarrassingly parallel: each block's tweak is alpha^i * T0, computed
 * independently of the data, and the data transform is E(P xor T) xor T.  The
 * portable path calls the block primitive once per 16 bytes through a function
 * pointer and XORs the tweak byte by byte, which measured **22.5x slower than
 * OpenSSL** on 64 KiB.  A backend that can encrypt 512 bytes per VAES group can
 * close that gap.
 *
 * Contract:
 *   - `len` is a multiple of 16 and covers whole blocks only.  Ciphertext
 *     stealing is handled by the caller, which never passes the final partial
 *     block (or the block before it) here.
 *   - `tweak` is the tweak for the FIRST block, in IEEE 1619 little-endian
 *     byte order, and is advanced in place to the tweak just past the last
 *     block processed (i.e. it is multiplied by alpha once per block).
 *   - `rk1` encrypts the data, `rk2` encrypts the tweak (only used by the
 *     caller to derive T0).
 *   - `decrypt` selects E or D for the data transform; the tweak is always
 *     applied by XOR on both sides.
 *   - `in == out` is legal.
 * A NULL slot means the backend has no bulk XTS kernel and the caller must use
 * the per-block path.
 */
typedef void (*aead_xts_bulk_fn)(uint8_t *out, const uint8_t *in, size_t len,
                                  uint8_t tweak[16], const uint8_t *rk,
                                  unsigned rounds, int decrypt);

/*
 * Bulk ARIA over whole 16-byte blocks.  ARIA carries its own key context
 * (aead_aria_key) rather than an aead_key, so it is not reachable through the
 * aead_key header that latches a backend; the slot is filled by the x86 tables
 * and the ARIA entry points resolve the backend themselves.
 *
 * Contract:
 *   - `rk` is the 12/14/16-round schedule (ek for encryption, dk for
 *     decryption); `rounds` is 12, 14 or 16.
 *   - `nblocks` is the number of whole blocks to process.  The kernel consumes
 *     only whole groups of sixteen and returns the number of blocks it
 *     processed; the caller runs the portable kernel over the remainder.
 *   - `in == out` is legal (each block is computed into a register before it is
 *     written).
 * A NULL slot means the backend does not accelerate ARIA.
 */
typedef size_t (*aead_aria_blocks_fn)(uint8_t *out, const uint8_t *in,
                                      size_t nblocks, const uint8_t *rk,
                                      unsigned rounds);

/*
 * Bulk Camellia over whole 16-byte blocks.  Camellia carries its own key
 * context (aead_camellia_key), so like ARIA it is not reachable through the
 * aead_key header that latches a backend; the slot is filled by the x86 tables
 * and the Camellia entry points resolve the backend themselves.
 *
 * Contract:
 *   - `rk` is the 64-bit big-endian schedule: the encryption schedule from
 *     aead_camellia_expand_key() for encryption, or the schedule produced by
 *     aead_camellia_layout_dec() for decryption; `rounds` is 18 or 24.
 *   - `nblocks` is the number of whole blocks to process.  The kernel consumes
 *     only whole groups of sixteen and returns the number of blocks it
 *     processed; the caller runs the portable kernel over the remainder.
 *   - `in == out` is legal (each block is computed into a register before it is
 *     written).
 * A NULL slot means the backend does not accelerate Camellia.
 */
typedef size_t (*aead_camellia_blocks_fn)(uint8_t *out, const uint8_t *in,
                                          size_t nblocks, const uint8_t *rk,
                                          unsigned rounds);

/*
 * Bulk single DES over whole 8-byte blocks.  DES carries its own key context
 * (aead_des_key), so like ARIA and Camellia it is not reachable through the
 * aead_key header that latches a backend; the slot is filled by the x86
 * tables and the DES entry points resolve the backend themselves.
 *
 * Contract:
 *   - `rk` is the 16-word 48-bit schedule produced by
 *     aead_des_expand_key_soft(); `decrypt != 0` walks it backwards.
 *   - `nblocks` is the number of whole blocks to process.  The kernel consumes
 *     only whole groups of 128 and returns the number of blocks it processed;
 *     the caller runs the portable kernel over the remainder.
 *   - `in == out` is legal (each block is computed into a register before it is
 *     written).
 * A NULL slot means the backend does not accelerate single DES.
 */
typedef size_t (*aead_des_blocks_fn)(uint8_t *out, const uint8_t *in,
                                     size_t nblocks, const uint64_t *rk,
                                     int decrypt);

/*
 * Bulk DES-EDE3 over whole 8-byte blocks.  The composition is the NIST CAVP /
 * OpenSSL one, C = E_{K3}(D_{K2}(E_{K1}(P))), with K1 innermost.
 *
 * Contract:
 *   - `rk1`, `rk2`, `rk3` are the 16-word schedules for K1, K2 and K3.
 *   - `nblocks` is the number of whole blocks to process.  The kernel consumes
 *     only whole groups of 128 and returns the number of blocks it processed;
 *     the caller runs the portable kernel over the remainder.
 *   - `in == out` is legal.
 * A NULL slot means the backend does not accelerate DES-EDE3.
 */
typedef size_t (*aead_des_ede3_blocks_fn)(uint8_t *out, const uint8_t *in,
                                          size_t nblocks,
                                          const uint64_t *rk1,
                                          const uint64_t *rk2,
                                          const uint64_t *rk3, int decrypt);

/*
 * Bulk SEED over whole 16-byte blocks.  SEED carries its own key context
 * (aead_seed_key), so like ARIA, Camellia and DES it is not reachable through
 * the aead_key header that latches a backend; the slot is filled by the x86
 * tables and the SEED entry points resolve the backend themselves.
 *
 * Contract:
 *   - `rk` is the host-order uint32_t[32] schedule produced by
 *     aead_seed_expand_key_soft(); `rounds` is 16.
 *   - `nblocks` is the number of whole blocks to process.  The kernel consumes
 *     only whole groups of sixteen and returns the number of blocks it
 *     processed; the caller runs the portable kernel over the remainder.
 *   - `in == out` is legal.
 * A NULL slot means the backend does not accelerate SEED.
 */
typedef size_t (*aead_seed_blocks_fn)(uint8_t *out, const uint8_t *in,
                                      size_t nblocks, const uint32_t *rk,
                                      unsigned rounds);

/*
 * APPEND-ONLY.  New members go at the END so that every existing positional
 * initialiser keeps its meaning and simply zero-fills the new slots; a NULL
 * slot means "this backend does not accelerate that primitive" and the caller
 * must fall back to the portable kernel.  Never reorder or insert.
 */
typedef struct aead_backend_ops {
    aead_aes_encrypt_block_fn  aes_encrypt_block;
    aead_aes_decrypt_block_fn  aes_decrypt_block;
    aead_aes_ctr_fn            aes_ctr;
    aead_aes_cbc_encrypt_fn    aes_cbc_encrypt;
    aead_aes_cbc_decrypt_fn    aes_cbc_decrypt;
    aead_sm4_encrypt_block_fn  sm4_encrypt_block;
    aead_sm4_decrypt_block_fn  sm4_decrypt_block;
    aead_sm4_ctr_fn            sm4_ctr;
    aead_ghash_fn              ghash;
    /* ---- appended; NULL = fall back to the portable kernel ---- */
    aead_chacha20_xor_fn       chacha20_xor;
    aead_poly1305_fn           poly1305;
    aead_gcm_fused_fn          gcm_fused;
    aead_xts_bulk_fn           xts_bulk;
    aead_aria_blocks_fn        aria_blocks;
    aead_camellia_blocks_fn    camellia_blocks;
    aead_des_blocks_fn         des_blocks;
    aead_des_ede3_blocks_fn    des_ede3_blocks;
    aead_seed_blocks_fn        seed_blocks;
} aead_backend_ops;

/* Internal dispatcher: never NULL; always returns a usable table. */
const aead_backend_ops *aead_ops_for(aead_backend backend);

/* The portable (soft) table, always present. */
extern const aead_backend_ops aead_soft_ops;

#ifdef __cplusplus
}
#endif

#endif /* AEAD_INTERNAL_H */
