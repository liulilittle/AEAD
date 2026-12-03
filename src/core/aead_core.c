/*
 * aead_core.c -- status strings, memory helpers, identity tables and the
 * small amount of context introspection every other translation unit needs.
 *
 * Nothing here touches a cipher; it is deliberately dependency-free so that a
 * build can link it before any kernel exists.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_internal.h"
#include "aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>

#if defined(AEAD_ARCH_ARM64)
/* Built-in KAT for the AArch64 crypto-extension backend (src/arm/selftest.c).
 * Compiled without ISA flags: it only calls through the published table. */
aead_status aead_arm_selftest(void);
#endif

#if defined(AEAD_ARCH_X86_64)
/* Built-in KAT for the x86-64 backends (src/x86/x86_selftest.c).  Also
 * compiled without ISA flags: it only calls through the published table, so it
 * cannot execute an instruction the CPU lacks. */
aead_status aead_x86_selftest(aead_backend backend);
#endif

#if defined(AEAD_ARCH_RISCV64) || defined(AEAD_ARCH_PPC64LE) || \
    defined(AEAD_ARCH_S390X) || defined(AEAD_ARCH_MIPS64) || \
    defined(AEAD_ARCH_LOONGARCH64)
/* Built-in KAT for the SP4 new-ISA backends (src/sp4/sp4_selftest.c).
 * Compiled without ISA flags: it only calls through the published table. */
aead_status aead_sp4_selftest(aead_backend backend);
#endif

/* ------------------------------------------------------------------ */
/* Status strings                                                      */
/* ------------------------------------------------------------------ */

/*
 * One entry per aead_status value.  The strings never carry the numeric value,
 * are never localised and never contain caller data: they are for logs only
 * and are not a control-flow input (see ERROR_MODEL.md section 7.3).
 */
const char *aead_status_str(aead_status status)
{
    switch (status) {
    case AEAD_OK:                    return "ok";
    case AEAD_ERR_INVALID_ARG:       return "invalid argument";
    case AEAD_ERR_NULL_PTR:          return "null pointer";
    case AEAD_ERR_BUFFER_TOO_SMALL:  return "buffer too small";
    case AEAD_ERR_STATE:             return "invalid state";
    case AEAD_ERR_OVERLAP:           return "overlapping buffers";
    case AEAD_ERR_NOT_SUPPORTED:     return "not supported";
    case AEAD_ERR_BACKEND_UNAVAILABLE: return "backend unavailable";
    case AEAD_ERR_KEY_LEN:           return "invalid key length";
    case AEAD_ERR_NONCE_LEN:         return "invalid nonce length";
    case AEAD_ERR_TAG_LEN:           return "invalid tag length";
    case AEAD_ERR_LENGTH_LIMIT:      return "length limit exceeded";
    case AEAD_ERR_INCOMPLETE_BLOCK:  return "incomplete block";
    case AEAD_ERR_DATA_UNIT_LEN:     return "invalid data unit length";
    case AEAD_ERR_COUNTER_EXHAUSTED: return "counter exhausted";
    case AEAD_ERR_AUTH_FAILED:       return "authentication failed";
    case AEAD_ERR_INTERNAL:          return "internal error";
    case AEAD_ERR_CTX_CORRUPT:       return "context corrupt";
    case AEAD_ERR_ABI_MISMATCH:      return "abi mismatch";
    case AEAD_ERR_AD_COUNT:          return "too many ad components";
    default:                         return "unknown status";
    }
}

/* ------------------------------------------------------------------ */
/* Memory helpers                                                      */
/* ------------------------------------------------------------------ */

/*
 * Volatile byte stores: the compiler may not drop them, and they are not
 * turned into memset() (which is exactly the transformation that removes a
 * key wipe from an optimised build).
 */
void aead_secure_zero(void *ptr, size_t len)
{
    volatile uint8_t *p = (volatile uint8_t *)ptr;

    if (p == NULL) {
        return;
    }
    while (len != 0u) {
        *p = 0u;
        p++;
        len--;
    }
}

/*
 * memcmp polarity: 0 when equal, 1 otherwise.  The loop body is unconditional,
 * so the running time depends only on `len`.  A NULL argument with len > 0 is
 * reported as "not equal" rather than dereferenced.
 */
int aead_ct_memcmp(const void *a, const void *b, size_t len)
{
    const uint8_t *pa = (const uint8_t *)a;
    const uint8_t *pb = (const uint8_t *)b;
    uint32_t diff = 0u;
    size_t i;

    if (len == 0u) {
        return 0;
    }
    if (pa == NULL || pb == NULL) {
        return 1;
    }
    for (i = 0u; i < len; i++) {
        diff |= (uint32_t)(pa[i] ^ pb[i]);
    }
    return (int)(1u - aead_ct_is_zero_u32(diff));
}

void aead_memxor(uint8_t *dst, const uint8_t *src, size_t len)
{
    size_t i;

    if (dst == NULL || src == NULL) {
        return;
    }
    for (i = 0u; i < len; i++) {
        dst[i] = (uint8_t)(dst[i] ^ src[i]);
    }
}

/*
 * Overlap test on integer addresses, so the comparison is defined behaviour
 * even for pointers into different objects.  An empty range overlaps nothing.
 */
int aead_ranges_overlap(const void *p, size_t len,
                        const void *q, size_t len2)
{
    uintptr_t a;
    uintptr_t b;

    if (p == NULL || q == NULL || len == 0u || len2 == 0u) {
        return 0;
    }
    a = (uintptr_t)p;
    b = (uintptr_t)q;
    if (a <= b) {
        return (b - a) < len;
    }
    return (a - b) < len2;
}

/* ------------------------------------------------------------------ */
/* Cipher / mode identity                                              */
/* ------------------------------------------------------------------ */

size_t aead_cipher_block_size(aead_cipher cipher)
{
    switch (cipher) {
    case AEAD_CIPHER_AES_128:
    case AEAD_CIPHER_AES_192:
    case AEAD_CIPHER_AES_256:
    case AEAD_CIPHER_SM4:
        return (size_t)AEAD_BLOCK_BYTES;
    case AEAD_CIPHER_CHACHA20:
        return (size_t)AEAD_CHACHA20_BLOCK_SIZE;
    default:
        return 0u;
    }
}

size_t aead_cipher_key_size(aead_cipher cipher)
{
    switch (cipher) {
    case AEAD_CIPHER_AES_128:
        return 16u;
    case AEAD_CIPHER_AES_192:
        return 24u;
    case AEAD_CIPHER_AES_256:
        return 32u;
    case AEAD_CIPHER_SM4:
        return (size_t)AEAD_SM4_KEY_SIZE;
    case AEAD_CIPHER_CHACHA20:
        return (size_t)AEAD_CHACHA20_KEY_SIZE;
    default:
        return 0u;
    }
}

/*
 * AES accepts every defined AES key length regardless of which aead_cipher id
 * names it: aead_cipher_key_size() is the canonical length to generate, and
 * the contract says so explicitly ("not merely a length that happens to pass
 * aead_cipher_key_len_ok()").
 */
int aead_cipher_key_len_ok(aead_cipher cipher, size_t key_len)
{
    switch (cipher) {
    case AEAD_CIPHER_AES_128:
    case AEAD_CIPHER_AES_192:
    case AEAD_CIPHER_AES_256:
        return key_len == 16u || key_len == 24u || key_len == 32u;
    case AEAD_CIPHER_SM4:
        return key_len == (size_t)AEAD_SM4_KEY_SIZE;
    case AEAD_CIPHER_CHACHA20:
        return key_len == (size_t)AEAD_CHACHA20_KEY_SIZE;
    default:
        return 0;
    }
}

const char *aead_cipher_name(aead_cipher cipher)
{
    switch (cipher) {
    case AEAD_CIPHER_NONE:    return "none";
    case AEAD_CIPHER_AES_128: return "AES-128";
    case AEAD_CIPHER_AES_192: return "AES-192";
    case AEAD_CIPHER_AES_256: return "AES-256";
    case AEAD_CIPHER_SM4:     return "SM4";
    case AEAD_CIPHER_CHACHA20: return "ChaCha20";
    default:                  return "unknown";
    }
}

const char *aead_mode_name(aead_mode mode)
{
    switch (mode) {
    case AEAD_MODE_NONE:               return "none";
    case AEAD_MODE_ECB:                return "ECB";
    case AEAD_MODE_CBC:                return "CBC";
    case AEAD_MODE_CFB128:             return "CFB128";
    case AEAD_MODE_OFB:                return "OFB";
    case AEAD_MODE_CTR:                return "CTR";
    case AEAD_MODE_XTS:                return "XTS";
    case AEAD_MODE_CMAC:               return "CMAC";
    case AEAD_MODE_GCM:                return "GCM";
    case AEAD_MODE_CCM:                return "CCM";
    case AEAD_MODE_EAX:                return "EAX";
    case AEAD_MODE_OCB:                return "OCB";
    case AEAD_MODE_SIV:                return "SIV";
    case AEAD_MODE_GCM_SIV:            return "GCM-SIV";
    case AEAD_MODE_CHACHA20_POLY1305:  return "ChaCha20-Poly1305";
    case AEAD_MODE_XCHACHA20_POLY1305: return "XChaCha20-Poly1305";
    default:                           return "unknown";
    }
}

const char *aead_backend_name(aead_backend backend)
{
    switch (backend) {
    case AEAD_BACKEND_AUTO:   return "auto";
    case AEAD_BACKEND_SOFT:   return "soft";
    case AEAD_BACKEND_AESNI:  return "aesni";
    case AEAD_BACKEND_AVX2:   return "avx2";
    case AEAD_BACKEND_VAES:   return "vaes";
    case AEAD_BACKEND_AVX512: return "avx512";
    case AEAD_BACKEND_GFNI:   return "gfni";
    case AEAD_BACKEND_NEON:   return "arm-ce";
    case AEAD_BACKEND_RISCV64:    return "riscv64";
    case AEAD_BACKEND_PPC64LE:    return "ppc64le";
    case AEAD_BACKEND_S390X:      return "s390x";
    case AEAD_BACKEND_MIPS64:     return "mips64";
    case AEAD_BACKEND_LOONGARCH:  return "loongarch";
    default:                  return "unknown";
    }
}

/* ------------------------------------------------------------------ */
/* Context introspection                                               */
/* ------------------------------------------------------------------ */

/* Forced-backend accessor; the storage lives in aead_cpu.c. */
aead_backend aead_backend_forced(void)
{
    return aead_cpu_forced_get();
}

/* Indexed by aead_ctx_kind; the last entry is the AEAD_CTX_KIND_COUNT guard. */
static const uint16_t aead_ctx_bytes_table[AEAD_CTX_KIND_COUNT] = {
    0u,                            /* FREE          */
    (uint16_t)AEAD_KEY_BYTES,      /* KEY           */
    (uint16_t)AEAD_SIV_KEY_BYTES,  /* SIV_KEY       */
    (uint16_t)AEAD_STREAM_CTX_BYTES,   /* STREAM    */
    (uint16_t)AEAD_XTS_CTX_BYTES,      /* XTS       */
    (uint16_t)AEAD_CMAC_CTX_BYTES,     /* CMAC      */
    (uint16_t)AEAD_GHASH_CTX_BYTES,    /* GHASH     */
    (uint16_t)AEAD_POLYVAL_CTX_BYTES,  /* POLYVAL   */
    (uint16_t)AEAD_CHACHA20_CTX_BYTES, /* CHACHA20  */
    (uint16_t)AEAD_POLY1305_CTX_BYTES, /* POLY1305  */
    (uint16_t)AEAD_SHA256_CTX_BYTES,   /* SHA256    */
    (uint16_t)AEAD_HMAC_SHA256_CTX_BYTES, /* HMAC   */
    (uint16_t)AEAD_HKDF_SHA256_CTX_BYTES, /* HKDF   */
    (uint16_t)AEAD_GCM_STREAM_BYTES,   /* GCM       */
    (uint16_t)AEAD_CCM_STREAM_BYTES,   /* CCM       */
    (uint16_t)AEAD_EAX_STREAM_BYTES,   /* EAX       */
    (uint16_t)AEAD_OCB_STREAM_BYTES,   /* OCB       */
    (uint16_t)AEAD_CCP_STREAM_BYTES,   /* CCP       */
    (uint16_t)AEAD_ANY_STREAM_BYTES    /* ANY       */
};

size_t aead_ctx_bytes(aead_ctx_kind kind)
{
    unsigned k = (unsigned)kind;

    if (k >= (unsigned)AEAD_CTX_KIND_COUNT) {
        return 0u;
    }
    return (size_t)aead_ctx_bytes_table[k];
}

size_t aead_ctx_align(aead_ctx_kind kind)
{
    unsigned k = (unsigned)kind;

    if (k == (unsigned)AEAD_CTX_KIND_FREE ||
        k >= (unsigned)AEAD_CTX_KIND_COUNT) {
        return 0u;
    }
    return 64u;
}

/*
 * A context is only trusted when the magic agrees with the kind it names, the
 * ABI revision matches, and the recorded state is in range.  That triple is
 * what makes a pointer to the wrong object report FREE instead of reading a
 * garbage field.
 */
static int aead_hdr_sane(const void *ctx)
{
    const aead_hdr *h;

    if (ctx == NULL) {
        return 0;
    }
    h = (const aead_hdr *)ctx;
    if ((unsigned)h->kind >= (unsigned)AEAD_CTX_KIND_COUNT) {
        return 0;
    }
    if (h->magic != (AEAD_HDR_MAGIC_BASE ^ (uint32_t)h->kind)) {
        return 0;
    }
    if (h->abi != (uint8_t)AEAD_ABI_VERSION) {
        return 0;
    }
    return (unsigned)h->state <= (unsigned)AEAD_STATE_FINAL;
}

aead_ctx_kind aead_ctx_kind_of(const void *ctx)
{
    if (!aead_hdr_sane(ctx)) {
        return AEAD_CTX_KIND_FREE;
    }
    return (aead_ctx_kind)((const aead_hdr *)ctx)->kind;
}

aead_state aead_ctx_state(const void *ctx)
{
    if (!aead_hdr_sane(ctx)) {
        return AEAD_STATE_FREE;
    }
    return (aead_state)((const aead_hdr *)ctx)->state;
}

/* ------------------------------------------------------------------ */
/* Key context accessors                                              */
/* ------------------------------------------------------------------ */

static int aead_key_sane(const aead_key *key_ctx)
{
    return key_ctx != NULL && aead_hdr_sane(key_ctx) &&
           aead_ctx_kind_of(key_ctx) == AEAD_CTX_KIND_KEY;
}

aead_cipher aead_key_cipher(const aead_key *key_ctx)
{
    if (!aead_key_sane(key_ctx)) {
        return AEAD_CIPHER_NONE;
    }
    return (aead_cipher)AEAD_KEY_HDR(key_ctx)->cipher;
}

aead_backend aead_key_backend(const aead_key *key_ctx)
{
    if (!aead_key_sane(key_ctx)) {
        return AEAD_BACKEND_AUTO;
    }
    return (aead_backend)AEAD_KEY_HDR(key_ctx)->backend;
}

unsigned aead_key_rounds(const aead_key *key_ctx)
{
    if (!aead_key_sane(key_ctx)) {
        return 0u;
    }
    return (unsigned)AEAD_KEY_HDR(key_ctx)->rounds;
}

void aead_key_clear(aead_key *key_ctx)
{
    if (key_ctx == NULL) {
        return;
    }
    aead_secure_zero(key_ctx, sizeof(*key_ctx));
}

/* ------------------------------------------------------------------ */
/* Backend self-test                                                  */
/* ------------------------------------------------------------------ */

/*
 * Each accelerated backend supplies its own built-in KAT so that a microcode or
 * hypervisor defect is caught at start-up instead of producing wrong
 * ciphertext.  A backend whose table is compiled in but has no vectors yet is
 * NOT_SUPPORTED, never a misleading AEAD_OK.
 */
aead_status aead_backend_selftest(aead_backend backend)
{
    switch (backend) {
    case AEAD_BACKEND_SOFT:
        return aead_soft_selftest();
    case AEAD_BACKEND_AUTO:
        return AEAD_ERR_INVALID_ARG;
#if defined(AEAD_ARCH_ARM64)
    case AEAD_BACKEND_NEON:
        if (!aead_backend_available(AEAD_BACKEND_NEON)) {
            return AEAD_ERR_BACKEND_UNAVAILABLE;
        }
        return aead_arm_selftest();
#endif
#if defined(AEAD_ARCH_X86_64)
    case AEAD_BACKEND_AESNI:
    case AEAD_BACKEND_AVX2:
    case AEAD_BACKEND_VAES:
    case AEAD_BACKEND_AVX512:
    case AEAD_BACKEND_GFNI:
        return aead_x86_selftest(backend);
#endif
#if defined(AEAD_ARCH_RISCV64) || defined(AEAD_ARCH_PPC64LE) || \
    defined(AEAD_ARCH_S390X) || defined(AEAD_ARCH_MIPS64) || \
    defined(AEAD_ARCH_LOONGARCH64)
    case AEAD_BACKEND_RISCV64:
    case AEAD_BACKEND_PPC64LE:
    case AEAD_BACKEND_S390X:
    case AEAD_BACKEND_MIPS64:
    case AEAD_BACKEND_LOONGARCH:
        /*
         * Same ordering as the default arm below: this case lists the five
         * SP4 architecture ids, but a build defines only one AEAD_ARCH_* --
         * the other four are ids this build never compiled.  Asking
         * aead_backend_available() first answered BACKEND_UNAVAILABLE for
         * them, while aead_backend_selftest's contract (aead_cpu.h:171 and
         * both docs/api/aead_cpu.*.md tables) reserves that value for a
         * compiled backend the CPU cannot run, and NOT_SUPPORTED for one
         * this build lacks.
         */
        if (!aead_backend_compiled(backend)) {
            return AEAD_ERR_NOT_SUPPORTED;
        }
        if (!aead_backend_available(backend)) {
            return AEAD_ERR_BACKEND_UNAVAILABLE;
        }
        return aead_sp4_selftest(backend);
#endif
    default:
        /*
         * "Not compiled in" must win over "CPU cannot run it", because the
         * latter is unknowable for a backend that has no table: aead_cpu_supports()
         * answers "does this CPU have the feature bits", not "is this backend
         * in this build", so querying availability first reported
         * BACKEND_UNAVAILABLE for ids this build never compiled.  All three
         * published descriptions of this function (aead_cpu.h:171 and both
         * docs/api/aead_cpu.*.md tables) list NOT_SUPPORTED for that case, and a
         * caller deciding whether to try a different backend cares about the
         * difference: UNAVAILABLE says "this machine is not capable" (no point
         * retrying here), NOT_SUPPORTED says "this build lacks it" (retrying
         * on another machine helps).
         *
         * Measured before the fix: ids 7..12 (all compiled=0 in this build)
         * returned -7 UNAVAILABLE.
         */
        if (!aead_backend_compiled(backend)) {
            return AEAD_ERR_NOT_SUPPORTED;
        }
        if (!aead_backend_available(backend)) {
            return AEAD_ERR_BACKEND_UNAVAILABLE;
        }
        return AEAD_ERR_NOT_SUPPORTED;
    }
}
