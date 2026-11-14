














































































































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
    AEAD_BACKEND_RISCV64         = 8,   /* RISC-V 64: gated on RVV; Zkn AES/SM4 kernels */
    AEAD_BACKEND_PPC64LE         = 9,   /* PowerPC64LE: hardware AES + VSX ChaCha20 */
    AEAD_BACKEND_S390X           = 10,  /* s390x: gated on VX; CPACF kernels */
    AEAD_BACKEND_MIPS64          = 11,  /* MIPS64: gated on MSA; bitsliced AES kernel */
    AEAD_BACKEND_LOONGARCH       = 12,  /* LoongArch64: gated on LSX; LSX AES kernel */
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
