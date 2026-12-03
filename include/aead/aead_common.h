/*
 * aead_common.h -- merged contract: core types, status codes, key context.
 *
 * This is the MERGED design (Plan A + Plan B).  Every decision is traceable to
 * CROSS_AUDIT_B_vs_A.md; the decision table is MERGE_PROPOSAL_B.md section 3.
 *
 * Design invariants (merged, testable):
 *   I1  No allocation in the cryptographic core.  Every context is a fixed
 *       published size.  The optional transport layer (src/net, built only
 *       with AEAD_BUILD_ASIO and not part of these headers) does allocate its
 *       reactor objects; that layer is not covered by this invariant.
 *   I2  No pointer inside a public context; a context may be memcpy'd and
 *       used at the new address.
 *   I3  Context sizes are identical on ILP32, LP64 and LLP64 (only uint8_t[N]
 *       and uint64_t fields, and only fixed-width scalars).
 *   I4  No `restrict`; exact in-place (out == in) is supported; partial
 *       overlap is AEAD_ERR_OVERLAP.
 *   I5  Every failure is a distinct negative aead_status.  No errno, no
 *       error queue, no abort, no exit.
 *   I6  Flags are latched at init and NEVER change ciphertext, tag or
 *       keystream; they affect error-path behaviour only.
 *   I7  update(len == 0) is a pure no-op: it does not advance the phase.
 *   I8  A one-shot operation is read-only on its key context, so one key
 *       context may be shared by any number of threads.
 *   I9  On AEAD_ERR_AUTH_FAILED a one-shot decrypt zeroises the caller's
 *       whole out buffer before returning.
 *   I10 No weak-key or nonce-reuse detection; both are the caller's job and
 *       are stated as such.
 *
 * Copyright waived (CC0-1.0).
 */

#ifndef AEAD_COMMON_H
#define AEAD_COMMON_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Build configuration                                                 */
/* ------------------------------------------------------------------ */

#if !defined(AEAD_API)
#  if defined(_WIN32) && defined(AEAD_BUILD_SHARED)
#    define AEAD_API __declspec(dllexport)
#  elif defined(_WIN32) && defined(AEAD_USE_SHARED)
#    define AEAD_API __declspec(dllimport)
#  elif defined(__GNUC__) && (__GNUC__ >= 4)
#    define AEAD_API __attribute__((visibility("default")))
#  else
#    define AEAD_API
#  endif
#endif

#if !defined(AEAD_ALIGN)
#  if defined(_MSC_VER)
#    define AEAD_ALIGN(n) __declspec(align(n))
#  elif defined(__GNUC__) || defined(__clang__)
#    define AEAD_ALIGN(n) __attribute__((aligned(n)))
#  else
#    define AEAD_ALIGN(n)
#  endif
#endif

#if defined(_MSC_VER)
#  define AEAD_INLINE static __inline
#elif defined(__GNUC__) || defined(__clang__)
#  define AEAD_INLINE static inline
#else
#  define AEAD_INLINE static
#endif

/*
 * AEAD_ALWAYS_INLINE -- force inlining where a kernel's register allocation
 * depends on it (an out-of-line call makes the compiler spill the whole working
 * set).  Spelling this as a bare __attribute__((always_inline)) is not portable:
 * MSVC does not understand the attribute at all and fails to parse the function
 * declaration, which is what broke the MSVC build of sha256_shani.c.
 */
#if defined(_MSC_VER)
#  define AEAD_ALWAYS_INLINE __forceinline
#elif defined(__GNUC__) || defined(__clang__)
#  define AEAD_ALWAYS_INLINE static inline __attribute__((always_inline))
#else
#  define AEAD_ALWAYS_INLINE static
#endif

/*
 * AEAD_NOINLINE -- the opposite contract, for a kernel that must NOT be folded
 * into its caller: sharing one frame makes the compiler spill the whole working
 * set.  Bare __attribute__((noinline)) is not portable for the same reason
 * AEAD_ALWAYS_INLINE exists (MSVC does not parse the attribute).
 */
#if defined(_MSC_VER)
#  define AEAD_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#  define AEAD_NOINLINE __attribute__((noinline))
#else
#  define AEAD_NOINLINE
#endif

/* Portable compile-time assertion (C99 and C++11). */
#define AEAD_STATIC_ASSERT(cond, tag) \
    typedef char aead_static_assert_##tag[(cond) ? 1 : -1]

/* ------------------------------------------------------------------ */
/* Sizes and limits                                                    */
/* ------------------------------------------------------------------ */

#define AEAD_BLOCK_BYTES            16u
#define AEAD_MAX_TAG_BYTES          16u
#define AEAD_SHA256_DIGEST_BYTES    32u
#define AEAD_SHA256_BLOCK_BYTES     64u
#define AEAD_POLY1305_KEY_BYTES     32u
#define AEAD_POLY1305_TAG_BYTES     16u

/*
 * Private header at offset 0 of every context, 16 bytes:
 *
 *   magic   u32  offset 0   0x41454144 ("AEAD" little-endian), 0 when free
 *   abi     u32  offset 4   AEAD_ABI_VERSION at init time
 *   kind    u16  offset 8   aead_ctx_kind
 *   phase   u16  offset 10  aead_state
 *   flags   u32  offset 12  latched AEAD_FLAG_* bits
 *
 * `abi` is what makes AEAD_ERR_ABI_MISMATCH reportable instead of reading past
 * the end of a context allocated by an older header (audit finding C11/X1).
 */
#define AEAD_HDR_BYTES              16u

/* Expanded key material sizes (fixed-width, so ABI-stable). */
#define AEAD_AES_RK_BYTES           240u   /* 15 round keys x 16 bytes        */
#define AEAD_SM4_RK_BYTES           128u   /* 32 round keys x 4 bytes         */
#define AEAD_AES_BCAST_BYTES        960u   /* 15 x 64, AVX-512 pre-broadcast  */

#define AEAD_ROUND16(n)             (((n) + 15u) & ~(size_t)15u)
#define AEAD_ROUND64(n)             (((n) + 63u) & ~(size_t)63u)

/* ------------------------------------------------------------------ */
/* Status codes                                                        */
/* ------------------------------------------------------------------ */

/*
 * AEAD_OK is 0 and every error is a distinct negative value, so
 * `st != AEAD_OK` and `st < 0` are equivalent.  Values are frozen for the
 * whole 1.x ABI and are appended to only.
 *
 * Codes -1..-16 are Plan A's set (adopted: its INCOMPLETE_BLOCK and
 * DATA_UNIT_LEN are genuinely distinct conditions Plan B folded into a single
 * generic "length" error; that generic code is deliberately NOT part of this
 * ABI, so no caller can confuse the two conditions).  Codes -17..-19 are
 * adopted from Plan B because they make the ABI check and the SIV component
 * limit separately reportable.
 */
typedef enum aead_status {
    AEAD_OK                       =   0,

    /* Caller contract violations, detectable without touching secrets. */
    AEAD_ERR_INVALID_ARG          =  -1,  /* value out of range for parameter  */
    AEAD_ERR_NULL_PTR             =  -2,  /* required pointer is NULL          */
    AEAD_ERR_BUFFER_TOO_SMALL     =  -3,  /* out_cap / tag_cap insufficient    */
    AEAD_ERR_STATE                =  -4,  /* call out of order, wrong direction*/
    AEAD_ERR_OVERLAP              =  -5,  /* illegal partial overlap           */

    /* Capability. */
    AEAD_ERR_NOT_SUPPORTED        =  -6,  /* not built in, or not offered      */
    AEAD_ERR_BACKEND_UNAVAILABLE  =  -7,  /* forced backend unusable on CPU    */

    /* Length domain. */
    AEAD_ERR_KEY_LEN              =  -8,  /* key_len invalid for the cipher    */
    AEAD_ERR_NONCE_LEN            =  -9,  /* nonce_len invalid for the mode    */
    AEAD_ERR_TAG_LEN              = -10,  /* tag_len invalid for the mode      */
    AEAD_ERR_LENGTH_LIMIT         = -11,  /* message/AAD beyond algorithm bound*/
    AEAD_ERR_INCOMPLETE_BLOCK     = -12,  /* final() with a residual block     */
    AEAD_ERR_DATA_UNIT_LEN        = -13,  /* XTS unit < 16 B or > 16 MiB       */
    AEAD_ERR_COUNTER_EXHAUSTED    = -14,  /* keystream counter domain used up  */

    /* Verification. */
    AEAD_ERR_AUTH_FAILED          = -15,  /* tag/padding mismatch; out wiped  */

    /* Defect or ABI disagreement; never an expected outcome. */
    AEAD_ERR_INTERNAL             = -16,  /* invariant violated; report a bug  */
    AEAD_ERR_CTX_CORRUPT          = -17,  /* context magic/kind mismatch       */
    AEAD_ERR_ABI_MISMATCH         = -18,  /* context ABI revision differs      */
    AEAD_ERR_AD_COUNT             = -19   /* SIV AD components > 126           */
} aead_status;

/* Stable, never-NULL, English description; "unknown status" for anything else. */
AEAD_API const char *aead_status_str(aead_status status);

/* ------------------------------------------------------------------ */
/* Operation flags                                                     */
/* ------------------------------------------------------------------ */

/*
 * Flags are validated at init, latched in the context header, and never
 * change afterwards (invariant I6).  No flag may change ciphertext, tag or
 * keystream; every flag affects error-path behaviour only, which is what
 * makes the flag set safe to grow and what the flag-parity test asserts.
 */
#define AEAD_FLAG_NONE                  0x00000000u

/* ECB/CBC: do not add or remove PKCS#7 padding. */
#define AEAD_FLAG_NO_PADDING            0x00000001u
/* CTR: increment only the low 32 bits and report exhaustion on wrap. */
#define AEAD_FLAG_CTR_LOW32             0x00000002u
/* One-shot decrypt: verify the tag without producing plaintext. */
#define AEAD_FLAG_VERIFY_ONLY           0x00000010u
/*
 * GCM only, test hook: accept input even past 2^32-2 blocks so the
 * exhaustion path is testable without hashing 64 GiB.  Never in production.
 * The bit is only accepted when the library is built with
 * AEAD_ENABLE_TEST_HOOKS; in a default build it is AEAD_ERR_INVALID_ARG.
 */
#define AEAD_FLAG_ALLOW_COUNTER_OVERFLOW 0x00000020u

#define AEAD_FLAG_ALL_MASK              0x00000033u

/* ------------------------------------------------------------------ */
/* Identity enumerations                                               */
/* ------------------------------------------------------------------ */

typedef enum aead_dir {
    AEAD_ENCRYPT                 = 0,
    AEAD_DECRYPT                 = 1
} aead_dir;

typedef enum aead_cipher {
    AEAD_CIPHER_NONE             = 0,
    AEAD_CIPHER_AES_128          = 1,
    AEAD_CIPHER_AES_192          = 2,
    AEAD_CIPHER_AES_256          = 3,
    AEAD_CIPHER_SM4              = 4,
    AEAD_CIPHER_CHACHA20         = 5,
    AEAD_CIPHER_COUNT            = 6
} aead_cipher;

/*
 * Modes.  Appended to only; AEAD_MODE_COUNT is the sentinel and is never a
 * valid mode.  A registry (aead_alg_get) enumerates the (cipher, mode) pairs
 * that a build actually offers; the registry's order is append-only within a
 * major version, which is what makes index-based enumeration stable.
 */
typedef enum aead_mode {
    AEAD_MODE_NONE               = 0,
    AEAD_MODE_ECB                = 1,
    AEAD_MODE_CBC                = 2,
    AEAD_MODE_CFB128             = 3,
    AEAD_MODE_OFB                = 4,
    AEAD_MODE_CTR                = 5,
    AEAD_MODE_XTS                = 6,
    AEAD_MODE_CMAC               = 7,
    AEAD_MODE_GCM                = 8,
    AEAD_MODE_CCM                = 9,
    AEAD_MODE_EAX                = 10,
    AEAD_MODE_OCB                = 11,
    AEAD_MODE_SIV                = 12,
    AEAD_MODE_GCM_SIV            = 13,
    AEAD_MODE_CHACHA20_POLY1305  = 14,
    AEAD_MODE_XCHACHA20_POLY1305 = 15,
    AEAD_MODE_COUNT              = 16
} aead_mode;

/*
 * Backends.  AEAD_BACKEND_AUTO is a request value only; a context always
 * latches a concrete id.  Declared here so crypto headers can take a backend
 * argument without pulling in CPU detection.
 */
typedef enum aead_backend {
    AEAD_BACKEND_AUTO            = 0,
    AEAD_BACKEND_SOFT            = 1,   /* portable C99, always available    */
    AEAD_BACKEND_AESNI           = 2,   /* x86-64: AES-NI + PCLMUL + SSE4.1  */
    AEAD_BACKEND_AVX2            = 3,   /* x86-64: + AVX2                    */
    AEAD_BACKEND_VAES            = 4,   /* x86-64: + VAES + VPCLMUL          */
    AEAD_BACKEND_AVX512          = 5,   /* x86-64: + AVX-512F/VL/BW          */
    AEAD_BACKEND_GFNI            = 6,   /* x86-64: + GFNI                    */
    AEAD_BACKEND_NEON            = 7,   /* AArch64: crypto extensions + NEON */
    /*
     * SP4 new-ISA backends (append-only).  Each is a separate table in
     * src/sp4/ and is selected only when its whole runtime capability set is
     * present; a CPU that lacks it must never latch the id (aead_cpu.c gates
     * on the corresponding AEAD_CPU_* feature bits).
     */
    AEAD_BACKEND_RISCV64         = 8,   /* RISC-V 64: gated on RVV; portable kernels */
    AEAD_BACKEND_PPC64LE         = 9,   /* PowerPC64LE: hardware AES + VSX ChaCha20 */
    AEAD_BACKEND_S390X           = 10,  /* s390x: gated on VX; portable kernels */
    AEAD_BACKEND_MIPS64          = 11,  /* MIPS64: portable kernels (no MSA code) */
    AEAD_BACKEND_LOONGARCH       = 12,  /* LoongArch64: gated on LSX; portable kernels */
    AEAD_BACKEND_COUNT           = 13
} aead_backend;

/* Context kinds, for diagnostics and for the kind check in the header. */
typedef enum aead_ctx_kind {
    AEAD_CTX_KIND_FREE           = 0,
    AEAD_CTX_KIND_KEY            = 1,
    AEAD_CTX_KIND_SIV_KEY        = 2,
    AEAD_CTX_KIND_STREAM         = 3,
    AEAD_CTX_KIND_XTS            = 4,
    AEAD_CTX_KIND_CMAC           = 5,
    AEAD_CTX_KIND_GHASH          = 6,
    AEAD_CTX_KIND_POLYVAL        = 7,
    AEAD_CTX_KIND_CHACHA20       = 8,
    AEAD_CTX_KIND_POLY1305       = 9,
    AEAD_CTX_KIND_SHA256         = 10,
    AEAD_CTX_KIND_HMAC_SHA256    = 11,
    AEAD_CTX_KIND_HKDF_SHA256    = 12,
    AEAD_CTX_KIND_GCM_STREAM     = 13,
    AEAD_CTX_KIND_CCM_STREAM     = 14,
    AEAD_CTX_KIND_EAX_STREAM     = 15,
    AEAD_CTX_KIND_OCB_STREAM     = 16,
    AEAD_CTX_KIND_CCP_STREAM     = 17,
    AEAD_CTX_KIND_ANY_STREAM     = 18,
    AEAD_CTX_KIND_COUNT          = 19
} aead_ctx_kind;

/* Lifecycle phase, stored in the header. */
typedef enum aead_state {
    AEAD_STATE_FREE              = 0,   /* all-zero storage, never initialised */
    AEAD_STATE_READY             = 1,   /* initialised; accepts aad/update     */
    AEAD_STATE_AAD               = 2,   /* absorbing AAD                       */
    AEAD_STATE_DATA              = 3,   /* absorbing message data              */
    AEAD_STATE_FINAL             = 4    /* final() succeeded                   */
} aead_state;

/* ------------------------------------------------------------------ */
/* Key context (shared by every AES/SM4 mode and AEAD)                 */
/* ------------------------------------------------------------------ */

/*
 * One key context serves every mode and every AEAD construction for one
 * cipher (Plan A's model, adopted).  It is 64-byte aligned and carries the
 * AVX-512 pre-broadcast cache, so the fastest backend needs no runtime
 * alignment check (Plan A's argument, adopted).
 *
 * Layout, 384 bytes = 6 x 64:
 *
 *   offset  size  field
 *   0        16   header (magic, abi, kind, phase, flags, cipher, backend,
 *                 rounds, key_len)
 *   16      240   AES round keys, 15 x 16 (SM4 uses the first 128 bytes)
 *   256      16   GCM / SM4-GCM hash subkey H = E(K, 0^128)
 *   272      16   OCB L_* = dbl(E(K, 0^128))
 *   288      16   OCB L_$ = dbl(L_*)
 *   304      16   CMAC K1
 *   320      16   CMAC K2
 *   336      48   reserved / tail padding
 *   ---------------------------------------------------------------
 *   384
 *
 * The per-key mode constants (H, L_*, L_$, K1, K2) are computed EAGERLY at
 * init, never lazily.  That is what makes a `const aead_key *` genuinely
 * immutable and therefore shareable across threads (audit finding C43: Plan A
 * failed this because its broadcast cache was filled on first use).
 *
 * There is NO 960-byte AVX-512 pre-broadcast cache.  The 15 broadcast round
 * keys fit in 15 of the 32 ZMM registers alongside 8 data registers and 4
 * bookkeeping registers (27 of 32), so the AVX-512 kernel broadcasts once per
 * KERNEL INVOCATION into registers.  For a 1 MiB message that is 15 broadcasts
 * instead of the 229 376 that a per-4-block-group broadcast would cost, and it
 * saves 960 bytes on every key context -- including the SM4 and ChaCha20 cases
 * that never use AES at all.
 */
#define AEAD_KEY_BYTES              384u
#define AEAD_KEY_ALIGN              64u

typedef struct aead_key {
    AEAD_ALIGN(AEAD_KEY_ALIGN) uint8_t opaque[AEAD_KEY_BYTES];
} aead_key;

/* 1 when key_len is valid for cipher. */
AEAD_API int aead_cipher_key_len_ok(aead_cipher cipher, size_t key_len);

/* Block size in bytes for cipher: 16 for AES/SM4, 64 for ChaCha20, 0 for
 * AEAD_CIPHER_NONE or an out-of-range value.  Never negative, never faults. */
AEAD_API size_t aead_cipher_block_size(aead_cipher cipher);

/* Canonical key length in bytes for cipher: 16/24/32 for AES-128/192/256,
 * 16 for SM4, 32 for ChaCha20, 0 for AEAD_CIPHER_NONE or out of range.  This
 * is the length to *generate*, not merely a length that happens to pass
 * aead_cipher_key_len_ok(). */
AEAD_API size_t aead_cipher_key_size(aead_cipher cipher);

/* Never NULL: "AES-128", "AES-192", "AES-256", "SM4", "ChaCha20", "none",
 * "unknown".  Static storage; safe from any thread; never freed. */
AEAD_API const char *aead_cipher_name(aead_cipher cipher);

/*
 * Expand `key` for `cipher` and latch the backend.  Eagerly computes every
 * per-key constant the mode layer needs, so no later call mutates the context.
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_INVALID_ARG (cipher out of
 * range, or AEAD_CIPHER_CHACHA20, which has no schedule),
 * AEAD_ERR_KEY_LEN, AEAD_ERR_NOT_SUPPORTED (cipher not built in), or
 * AEAD_ERR_BACKEND_UNAVAILABLE.  On failure the context is fully zeroised.
 */
AEAD_API aead_status aead_key_init(aead_key *key_ctx, aead_cipher cipher,
                                   const uint8_t *key, size_t key_len);

/* As aead_key_init(), with an explicit backend (AEAD_BACKEND_AUTO allowed). */
AEAD_API aead_status aead_key_init_ex(aead_key *key_ctx, aead_cipher cipher,
                                      const uint8_t *key, size_t key_len,
                                      aead_backend backend);

/* Wipe the whole context.  Safe on NULL, safe twice, safe on a zeroed blob. */
AEAD_API void aead_key_clear(aead_key *key_ctx);

/* Cipher latched at init; AEAD_CIPHER_NONE for an uninitialised context. */
AEAD_API aead_cipher aead_key_cipher(const aead_key *key_ctx);

/* Backend latched at init; AEAD_BACKEND_AUTO for an uninitialised context. */
AEAD_API aead_backend aead_key_backend(const aead_key *key_ctx);

/* AES rounds (10/12/14) or 0 for a non-AES or uninitialised context. */
AEAD_API unsigned aead_key_rounds(const aead_key *key_ctx);

/* ------------------------------------------------------------------ */
/* Byte spans                                                          */
/* ------------------------------------------------------------------ */

/*
 * Non-owning (pointer, length) pair.  `ptr` may be NULL only when `len` is
 * zero.  Used for SIV's ordered AD components and for the generic AEAD
 * parameter struct.
 */
typedef struct aead_buf {
    const uint8_t *ptr;
    size_t         len;
} aead_buf;

/* ------------------------------------------------------------------ */
/* Memory helpers                                                      */
/* ------------------------------------------------------------------ */

/* Zeroise with volatile stores the optimiser may not elide.  NULL+0 is a no-op. */
AEAD_API void aead_secure_zero(void *ptr, size_t len);

/*
 * Constant-time comparison with **memcmp polarity**: returns 0 when the
 * `len` bytes are equal and 1 otherwise (audit finding A-B3: the inverted
 * polarity of Plan B's helper turns a mechanical memcmp substitution into a
 * forgery acceptance).  Running time depends only on `len`.
 */
AEAD_API int aead_ct_memcmp(const void *a, const void *b, size_t len);

/* dst ^= src for `len` bytes; dst and src must not overlap. */
AEAD_API void aead_memxor(uint8_t *dst, const uint8_t *src, size_t len);

/* 1 when [p,p+len) and [q,q+len2) partially overlap; 1 for exact equality too. */
AEAD_API int aead_ranges_overlap(const void *p, size_t len,
                                 const void *q, size_t len2);

/* ------------------------------------------------------------------ */
/* Context introspection (diagnostics; never needed for correct use)   */
/* ------------------------------------------------------------------ */

/* Runtime size of a context kind, in bytes; 0 for an unknown kind. */
AEAD_API size_t aead_ctx_bytes(aead_ctx_kind kind);

/* Runtime alignment requirement; 0 for an unknown kind. */
AEAD_API size_t aead_ctx_align(aead_ctx_kind kind);

/* Kind recorded in `ctx`; AEAD_CTX_KIND_FREE when invalid. */
AEAD_API aead_ctx_kind aead_ctx_kind_of(const void *ctx);

/* Phase recorded in `ctx`; AEAD_STATE_FREE when invalid. */
AEAD_API aead_state aead_ctx_state(const void *ctx);

/* Never NULL: "ECB", "CBC", "CFB128", "OFB", "CTR", "XTS", "CMAC", "GCM",
 * "CCM", "EAX", "OCB", "SIV", "GCM-SIV", "ChaCha20-Poly1305",
 * "XChaCha20-Poly1305", "none", "unknown".  Static storage; safe from any
 * thread; never freed. */
AEAD_API const char *aead_mode_name(aead_mode mode);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* AEAD_COMMON_H */
