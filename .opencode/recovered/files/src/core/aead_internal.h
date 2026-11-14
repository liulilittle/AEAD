

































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

/* Initialise a key context's 16-byte header: magic, ABI version, kind, state,
 * flags, cipher, backend, rounds and key length.  Every field is written
 * explicitly so a new field cannot be left uninitialised. */
AEAD_INLINE void aead_hdr_init(void *ctx, aead_ctx_kind kind,
                                      aead_cipher cipher, aead_backend backend,
                                      uint8_t rounds, uint8_t key_len,
                                      uint8_t flags) {
    aead_hdr *h = AEAD_HDR_OF(ctx);
    h->magic    = AEAD_HDR_MAGIC_BASE ^ (uint32_t)kind;
    h->abi      = (uint8_t)AEAD_ABI_VERSION;
    h->kind     = (uint8_t)kind;
    h->state    = (uint8_t)AEAD_STATE_READY;
    h->rounds   = rounds;
    h->cipher   = (uint8_t)cipher;
    h->backend  = (uint8_t)backend;
    h->rounds   = rounds;
    h->key_len  = key_len;
AEAD_INLINE int aead_hdr_valid(const void *ctx, aead_ctx_kind kind) {
    const aead_hdr *h;
    if (ctx == NULL) {
/* 1 when `ctx` is non-NULL and its header matches `kind` (magic, ABI and
 * kind all agree).  Every public entry point calls this before touching the
 * context, so a stale or foreign pointer is rejected without dereferencing it
    return h->magic == (AEAD_HDR_MAGIC_BASE ^ (uint32_t)kind)
AEAD_INLINE int aead_hdr_valid(const void *ctx, aead_ctx_kind kind) {
        && h->kind == (uint8_t)kind;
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

/*
 * The 64-bit accessors below are NOT cosmetic: gs_rev16() in GCM-SIV calls
 * them twice per 16-byte block, and a byte-at-a-time body made that reversal
 * 74% of the mode's run time (measured, SP115).  Each is therefore a memcpy
 * plus a host-appropriate swap.
 *
 * The host order has to be resolved HERE rather than left to "memcpy into a










































/* Byte-reverse a 64-bit word.  UNCONDITIONALLY -- the host order is applied by
 * the callers below, not here.  Making this a no-op on big-endian hosts (an
 * easy mistake, since "swap to host order" is a common meaning) breaks
 * aead_load_le64(), which on a big-endian host needs the reversal: it passed
 * x86-64 and broke GCM-SIV on s390x/mips64. */
AEAD_INLINE uint64_t aead_bswap64(uint64_t v) {
#if defined(__GNUC__) || defined(__clang__)
    return __builtin_bswap64(v);
#else
    return ((v & 0x00000000000000FFull) << 56)
         | ((v & 0x000000000000FF00ull) << 40)
         | ((v & 0x0000000000FF0000ull) << 24)
         | ((v & 0x00000000FF000000ull) << 8)
         | ((v & 0x000000FF00000000ull) >> 8)
         | ((v & 0x0000FF0000000000ull) >> 24)
         | ((v & 0x00FF000000000000ull) >> 40)
         | ((v & 0xFF00000000000000ull) >> 56);
#endif
}

/* memcpy yields the bytes interpreted in HOST order.  Converting that to the
 * requested order means swapping exactly when the host order differs.
 *
 * These use __builtin_memcpy, not memcpy: Ubuntu's gcc predefines
 * _FORTIFY_SOURCE=3, which rewrites a fixed 8-byte memcpy whose destination
 * size is only known at run time into an out-of-line __memcpy_chk() call.
 * gs_rev16() sits in a loop whose scratch buffer is a 2 KiB stack array, so
 * that is exactly the case: measured 12 memcpy references and two calls per
 * block, which cancelled the whole point of the 64-bit rewrite (GCM-SIV moved
 * 1.5091 -> 1.4992 cpb instead of the ~4x the reversal's share predicted).
 * __builtin_memcpy is not intercepted and compiles to one load/store. */
/* The 32-bit pair is byte-at-a-time for the same reason the 64-bit pair used to
 * be: it is simple and obviously correct.  That is fine for a one-off header
 * field, but SM4's wide kernel calls it 64 times per 16 blocks when scattering
 * its transposed state, and gcc turns the four byte-stores into a long
 * vpinsrb/vinsertps chain: measured 0.78 cpb of a kernel that should cost
 * ~0.6.  The scan/swap form is one load/store per dword: 0.78 -> 0.29 cpb
    AEAD_MEMCPY_SMALL(&v, p, sizeof(v));
AEAD_INLINE uint32_t aead_load_be32(const uint8_t *p) {
    v = __builtin_bswap32(v);
    AEAD_MEMCPY_SMALL(&v, p, sizeof(v));
#if !AEAD_HOST_BIG_ENDIAN
    v = __builtin_bswap32(v);
#endif
AEAD_INLINE uint64_t aead_load_be64(const uint8_t *p) {
    uint64_t v;
    AEAD_MEMCPY_SMALL(&v, p, sizeof(v));
/* Byte-order helpers: load/store without an unaligned access.  Each copies
 * through a local (AEAD_MEMCPY_SMALL, so no alignment requirement) and byte
 * swaps only on the host that needs it.  Use these rather than a cast --
 * `*(const uint32_t *)p` is undefined for unaligned `p`. */
AEAD_INLINE uint64_t aead_load_be64(const uint8_t *p) {
    uint64_t v;
AEAD_INLINE uint32_t aead_load_le32(const uint8_t *p) {
#if !AEAD_HOST_BIG_ENDIAN
    AEAD_MEMCPY_SMALL(&v, p, sizeof(v));
#if AEAD_HOST_BIG_ENDIAN
    v = __builtin_bswap32(v);
#endif
    return v;
}

AEAD_INLINE uint64_t aead_load_le64(const uint8_t *p) {
    uint64_t v;
    AEAD_MEMCPY_SMALL(&v, p, sizeof(v));
#if AEAD_HOST_BIG_ENDIAN
    v = aead_bswap64(v);
#endif
AEAD_INLINE uint64_t aead_load_le64(const uint8_t *p) {
    uint64_t v;
    AEAD_MEMCPY_SMALL(&v, p, sizeof(v));
#if AEAD_HOST_BIG_ENDIAN
    v = aead_bswap64(v);
 * "Does a size_t length exceed this spec limit?"
    return v;
}


























 */
#  define AEAD_LEN_EXCEEDS(len, limit) \
    ((void)(len), (void)(limit), 0)
#endif

AEAD_INLINE void aead_store_be32(uint8_t *p, uint32_t v) {
#if !AEAD_HOST_BIG_ENDIAN
    v = __builtin_bswap32(v);
#endif
    AEAD_MEMCPY_SMALL(p, &v, sizeof(v));
}

AEAD_INLINE void aead_store_be64(uint8_t *p, uint64_t v) {
#if !AEAD_HOST_BIG_ENDIAN
    v = aead_bswap64(v);
#endif
    AEAD_MEMCPY_SMALL(p, &v, sizeof(v));
}

AEAD_INLINE void aead_store_le32(uint8_t *p, uint32_t v) {
#if AEAD_HOST_BIG_ENDIAN
    v = __builtin_bswap32(v);
#endif
    AEAD_MEMCPY_SMALL(p, &v, sizeof(v));
}

AEAD_INLINE void aead_store_le64(uint8_t *p, uint64_t v) {
AEAD_INLINE void aead_store_le32(uint8_t *p, uint32_t v) {
    v = aead_bswap64(v);
    v = __builtin_bswap32(v);
    AEAD_MEMCPY_SMALL(p, &v, sizeof(v));
    AEAD_MEMCPY_SMALL(p, &v, sizeof(v));
}

/* Little-endian 64-bit store. */
AEAD_INLINE void aead_store_le64(uint8_t *p, uint64_t v) {
#if AEAD_HOST_BIG_ENDIAN
    v = aead_bswap64(v);
#endif
    AEAD_MEMCPY_SMALL(p, &v, sizeof(v));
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

/* 1 when v == 0, else 0 -- VALID ONLY for v in 0..0x7FFFFFFF (i.e. bit 31 clear).
 * The shift (v-1) >> 31 sets bit 0 for v in [1, 2^31-1] and for v in
 * [2^31, 2^32-1], so a v with bit 31 set is misreported as zero.  Every
 * caller in this tree passes a byte-wise OR of XORs (domain 0..0xFF), so
 * the restriction holds; do not call it with arbitrary 32-bit values. */
AEAD_INLINE uint32_t aead_ct_is_zero_u32(uint32_t v) {
AEAD_INLINE uint8_t aead_ct_eq_u8(uint8_t a, uint8_t b) {
    uint32_t v = (uint32_t)(a ^ b);
    return (uint8_t)(0u - aead_ct_is_zero_u32(v));
/* 0xFF when a == b, else 0x00. */
AEAD_INLINE uint8_t aead_ct_eq_u8(uint8_t a, uint8_t b) {
/* ------------------------------------------------------------------ */
/* Backend kernel table                                               */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/* Backend kernel table                                               */
/* ------------------------------------------------------------------ */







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
    /* ---- appended; NULL = fall back to the per-block loop ---- */
    aead_aes_encrypt_blocks_fn aes_encrypt_blocks;
    aead_aes_decrypt_blocks_fn aes_decrypt_blocks;
    aead_sm4_encrypt_blocks_fn sm4_encrypt_blocks;
    aead_sm4_decrypt_blocks_fn sm4_decrypt_blocks;
} aead_backend_ops;

/* Internal dispatcher: never NULL; always returns a usable table. */
const aead_backend_ops *aead_ops_for(aead_backend backend);

/* The portable (soft) table, always present. */
extern const aead_backend_ops aead_soft_ops;

#ifdef __cplusplus
}
#endif

#endif /* AEAD_INTERNAL_H */
