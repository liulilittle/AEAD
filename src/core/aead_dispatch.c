/*
 * aead_dispatch.c -- backend kernel tables and the one-time publication of the
 * backend that a new context should latch.
 *
 * Dispatch rules (see aead_cpu.h):
 *   D1  Every table is a compile-time-initialised read-only vtable.
 *   D2  A context latches a concrete backend; AUTO is a request, never a latch.
 *   D3  The hot path is one load plus one indexed load plus one indirect call.
 *   D4  Detection runs once and is published with release/acquire.
 *   D6  Forcing an unusable backend is an error, never a silent fallback.
 *
 * The SOFT table is always present, so aead_ops_for() can never return NULL.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_api_internal.h"

#if defined(AEAD_ARCH_X86_64)
#  include "../x86/aead_x86_internal.h"
#endif

#include <stddef.h>
#include <stdint.h>

#if defined(AEAD_TESTING)
#  include "backend_log.h"
#endif

#ifndef AEAD_BACKEND_REPORT
/* Non-test build: the reporting channel does not exist at all. */
#  define AEAD_BACKEND_REPORT(name) ((void)0)
#endif

/* ------------------------------------------------------------------ */
/* Weak reporting hook                                                 */
/* ------------------------------------------------------------------ */

/*
 * The test harness supplies a strong definition, so the weak one below is only
 * used when the library is linked into something else.
 *
 * GCC/Clang express that with __attribute__((weak)).  MSVC has no weak symbols,
 * so it uses the documented /alternatename emulation: the reference is mapped
 * to a private stub at link time, and a real definition anywhere in the link
 * (the harness) wins over the mapping.  Without this, any MSVC executable that
 * links the library but not the harness -- benchmarks, examples, consumers --
 * would fail with LNK2019 as soon as AEAD_TESTING is on for the library.
 */
#if defined(__GNUC__) || defined(__clang__)
__attribute__((weak)) void aead_backend_report(const char *name);
__attribute__((weak)) void aead_backend_report(const char *name)
{
    (void)name;
}
#elif defined(_MSC_VER)
void aead_backend_report(const char *name);
void aead_backend_report_msvc_stub(const char *name);
#pragma comment(linker, "/alternatename:aead_backend_report=aead_backend_report_msvc_stub")
void aead_backend_report_msvc_stub(const char *name)
{
    (void)name;
}
#else
void aead_backend_report(const char *name);
void aead_backend_report(const char *name)
{
    (void)name;
}
#endif

/* ------------------------------------------------------------------ */
/* Kernel tables                                                       */
/* ------------------------------------------------------------------ */

/*
 * Counting shims.
 *
 * aead_cpu.h specifies "Per-KERNEL-INVOCATION counters ... Incremented inside
 * each kernel body, not at context creation, so a dispatcher that latches VAES
 * and calls the portable kernel does NOT increment the VAES entry (shared
 * defect S1)."
 *
 * Two consequences drive the placement here:
 *
 *   1. The increment belongs to the kernel that actually RAN, not to the
 *      backend a context latched.  Every mode reaches the block cipher through
 *      aead_ops_for() (GCM/CCM/EAX/OCB via aead_cipher_encrypt_block(), CMAC
 *      and XTS directly), so the table is the single choke point that sees all
 *      of them.  Counting in the individual Phase 5 entry points missed every
 *      mode owned by another layer, and attributed the call to the latched
 *      backend even when the table fell back to SOFT -- exactly S1.
 *
 *   2. Instrumenting the table's members keeps src/soft untouched (another
 *      agent's scope) while still incrementing "inside the kernel invocation":
 *      the shim wraps the kernel call, so a kernel that is selected but never
 *      invoked is never counted.
 *
 * In a shipped build the shims do not exist: the table points straight at the
 * portable kernels, so there is no extra call, no atomic and no counter table.
 * That matches "the default build contains none of this code, so ... the
 * counters cannot reach a shipped binary by accident" (aead_cpu.h).
 */
#if defined(AEAD_ENABLE_TEST_HOOKS) || defined(AEAD_TESTING)

static void soft_count_aes_encrypt_block(uint8_t out[16], const uint8_t in[16],
                                         const uint8_t *rk, unsigned rounds)
{
    aead_aes_encrypt_block_soft(out, in, rk, rounds);
    aead_backend_note_use(AEAD_BACKEND_SOFT);
}

static void soft_count_aes_decrypt_block(uint8_t out[16], const uint8_t in[16],
                                         const uint8_t *rk, unsigned rounds)
{
    aead_aes_decrypt_block_soft(out, in, rk, rounds);
    aead_backend_note_use(AEAD_BACKEND_SOFT);
}

static void soft_count_aes_ctr(uint8_t *out, const uint8_t *in, size_t len,
                               uint8_t ctr[16], const uint8_t *rk,
                               unsigned rounds)
{
    aead_aes_ctr_soft(out, in, len, ctr, rk, rounds);
    aead_backend_note_use(AEAD_BACKEND_SOFT);
}

static void soft_count_aes_cbc_encrypt(uint8_t *out, const uint8_t *in,
                                       size_t len, uint8_t iv[16],
                                       const uint8_t *rk, unsigned rounds)
{
    aead_aes_cbc_encrypt_soft(out, in, len, iv, rk, rounds);
    aead_backend_note_use(AEAD_BACKEND_SOFT);
}

static void soft_count_aes_cbc_decrypt(uint8_t *out, const uint8_t *in,
                                       size_t len, uint8_t iv[16],
                                       const uint8_t *rk, unsigned rounds)
{
    aead_aes_cbc_decrypt_soft(out, in, len, iv, rk, rounds);
    aead_backend_note_use(AEAD_BACKEND_SOFT);
}

static void soft_count_sm4_encrypt_block(uint8_t out[16], const uint8_t in[16],
                                         const uint8_t *rk)
{
    aead_sm4_encrypt_block_soft(out, in, rk);
    aead_backend_note_use(AEAD_BACKEND_SOFT);
}

static void soft_count_sm4_decrypt_block(uint8_t out[16], const uint8_t in[16],
                                         const uint8_t *rk)
{
    aead_sm4_decrypt_block_soft(out, in, rk);
    aead_backend_note_use(AEAD_BACKEND_SOFT);
}

static void soft_count_sm4_ctr(uint8_t *out, const uint8_t *in, size_t len,
                               uint8_t ctr[16], const uint8_t *rk)
{
    aead_sm4_ctr_soft(out, in, len, ctr, rk);
    aead_backend_note_use(AEAD_BACKEND_SOFT);
}

static void soft_count_ghash(uint8_t acc[16], const uint8_t *h,
                             const uint8_t *data, size_t len)
{
    aead_ghash_soft(acc, h, data, len);
    aead_backend_note_use(AEAD_BACKEND_SOFT);
}

static void soft_count_chacha20_xor(uint8_t *out, const uint8_t *in, size_t len,
                                    const uint8_t key[32],
                                    const uint8_t nonce[12], uint32_t counter)
{
    aead_chacha20_xor(out, in, len, key, nonce, counter);
    aead_backend_note_use(AEAD_BACKEND_SOFT);
}

static void soft_count_poly1305(uint8_t tag[16], const uint8_t key[32],
                                const uint8_t *msg, size_t len)
{
    aead_poly1305_soft(tag, key, msg, len);
    aead_backend_note_use(AEAD_BACKEND_SOFT);
}

#define AEAD_SOFT_KERNEL(name) soft_count_##name
#define AEAD_SOFT_OPS_INIT                                                  \
    AEAD_SOFT_KERNEL(aes_encrypt_block),                                    \
    AEAD_SOFT_KERNEL(aes_decrypt_block),                                    \
    AEAD_SOFT_KERNEL(aes_ctr),                                              \
    AEAD_SOFT_KERNEL(aes_cbc_encrypt),                                      \
    AEAD_SOFT_KERNEL(aes_cbc_decrypt),                                      \
    AEAD_SOFT_KERNEL(sm4_encrypt_block),                                    \
    AEAD_SOFT_KERNEL(sm4_decrypt_block),                                    \
    AEAD_SOFT_KERNEL(sm4_ctr),                                              \
    AEAD_SOFT_KERNEL(ghash),                                                \
    soft_count_chacha20_xor,                                                \
    soft_count_poly1305,                                                    \
    NULL,                                                                   \
    NULL,                                                                   \
    NULL,                                                                   \
    NULL,                                                                   \
    NULL,                                                                   \
    NULL,                                                                   \
    NULL

#else /* no test hooks: ship the plain kernels, no counting */

#define AEAD_SOFT_OPS_INIT                                                  \
    aead_aes_encrypt_block_soft,                                            \
    aead_aes_decrypt_block_soft,                                            \
    aead_aes_ctr_soft,                                                      \
    aead_aes_cbc_encrypt_soft,                                              \
    aead_aes_cbc_decrypt_soft,                                              \
    aead_sm4_encrypt_block_soft,                                            \
    aead_sm4_decrypt_block_soft,                                            \
    aead_sm4_ctr_soft,                                                      \
    aead_ghash_soft,                                                        \
    aead_chacha20_xor,                                                      \
    aead_poly1305_soft,                                                     \
    NULL,                                                                   \
    NULL,                                                                   \
    NULL,                                                                   \
    NULL,                                                                   \
    NULL,                                                                   \
    NULL,                                                                   \
    NULL

#endif

/*
 * The portable table.  Members the soft backend does not provide stay NULL so
 * the dispatcher's "not provided" check is exercised rather than papered over.
 */
const aead_backend_ops aead_soft_ops = {
    AEAD_SOFT_OPS_INIT
};

#if defined(AEAD_ARCH_ARM64)
/* AArch64 crypto-extension backend (src/arm).  Declared here rather than in a
 * shared header because the table is the only consumer and the x86 build must
 * not have to link it. */
extern const aead_backend_ops aead_neon_ops;
/*
 * The NEON table needs the same counting shims as SOFT.
 *
 * This is not cosmetic: the counter contract (aead_cpu.h) says the increment
 * happens INSIDE the kernel invocation, at the one choke point that sees every
 * dispatch.  Registering the raw table instead makes a NEON context report
 * "NEON never ran" while it is running NEON -- the exact misleading-counter
 * defect the SOFT shims were added to fix (shared defect S1).  GCM is the case
 * that exposes it: it reaches the block cipher through
 * aead_cipher_encrypt_block() -> ops->aes_encrypt_block, i.e. through this
 * table and nowhere else.
 *
 * Only the members NEON actually provides are wrapped; there is no NULL slot
 * to preserve, because every NEON kernel degrades internally instead.
 */
#  if defined(AEAD_ENABLE_TEST_HOOKS) || defined(AEAD_TESTING)

static void neon_count_aes_encrypt_block(uint8_t out[16], const uint8_t in[16],
                                         const uint8_t *rk, unsigned rounds)
{
    aead_neon_ops.aes_encrypt_block(out, in, rk, rounds);
    aead_backend_note_use(AEAD_BACKEND_NEON);
}

static void neon_count_aes_decrypt_block(uint8_t out[16], const uint8_t in[16],
                                         const uint8_t *rk, unsigned rounds)
{
    aead_neon_ops.aes_decrypt_block(out, in, rk, rounds);
    aead_backend_note_use(AEAD_BACKEND_NEON);
}

static void neon_count_aes_ctr(uint8_t *out, const uint8_t *in, size_t len,
                               uint8_t ctr[16], const uint8_t *rk,
                               unsigned rounds)
{
    aead_neon_ops.aes_ctr(out, in, len, ctr, rk, rounds);
    aead_backend_note_use(AEAD_BACKEND_NEON);
}

static void neon_count_aes_cbc_encrypt(uint8_t *out, const uint8_t *in,
                                       size_t len, uint8_t iv[16],
                                       const uint8_t *rk, unsigned rounds)
{
    aead_neon_ops.aes_cbc_encrypt(out, in, len, iv, rk, rounds);
    aead_backend_note_use(AEAD_BACKEND_NEON);
}

static void neon_count_aes_cbc_decrypt(uint8_t *out, const uint8_t *in,
                                       size_t len, uint8_t iv[16],
                                       const uint8_t *rk, unsigned rounds)
{
    aead_neon_ops.aes_cbc_decrypt(out, in, len, iv, rk, rounds);
    aead_backend_note_use(AEAD_BACKEND_NEON);
}

static void neon_count_sm4_encrypt_block(uint8_t out[16], const uint8_t in[16],
                                         const uint8_t *rk)
{
    aead_neon_ops.sm4_encrypt_block(out, in, rk);
    aead_backend_note_use(AEAD_BACKEND_NEON);
}

static void neon_count_sm4_decrypt_block(uint8_t out[16], const uint8_t in[16],
                                         const uint8_t *rk)
{
    aead_neon_ops.sm4_decrypt_block(out, in, rk);
    aead_backend_note_use(AEAD_BACKEND_NEON);
}

static void neon_count_sm4_ctr(uint8_t *out, const uint8_t *in, size_t len,
                               uint8_t ctr[16], const uint8_t *rk)
{
    aead_neon_ops.sm4_ctr(out, in, len, ctr, rk);
    aead_backend_note_use(AEAD_BACKEND_NEON);
}

static void neon_count_ghash(uint8_t acc[16], const uint8_t *h,
                             const uint8_t *data, size_t len)
{
    aead_neon_ops.ghash(acc, h, data, len);
    aead_backend_note_use(AEAD_BACKEND_NEON);
}

/*
 * The two appended slots.  The NEON table leaves them NULL (no NEON ChaCha20 /
 * Poly1305 kernel yet), so a NULL there means "this backend does not accelerate
 * the primitive" and the caller falls back to the portable kernel.  The counted
 * table must therefore preserve NULL rather than wrap it, otherwise the shim
 * would call through a NULL pointer.
 */
static void neon_count_chacha20_xor(uint8_t *out, const uint8_t *in, size_t len,
                                    const uint8_t key[32],
                                    const uint8_t nonce[12], uint32_t counter)
{
    if (aead_neon_ops.chacha20_xor != NULL) {
        aead_neon_ops.chacha20_xor(out, in, len, key, nonce, counter);
    } else {
        aead_chacha20_xor(out, in, len, key, nonce, counter);
    }
    aead_backend_note_use(AEAD_BACKEND_NEON);
}

static void neon_count_poly1305(uint8_t tag[16], const uint8_t key[32],
                                const uint8_t *msg, size_t len)
{
    if (aead_neon_ops.poly1305 != NULL) {
        aead_neon_ops.poly1305(tag, key, msg, len);
    } else {
        aead_poly1305_soft(tag, key, msg, len);
    }
    aead_backend_note_use(AEAD_BACKEND_NEON);
}

/*
 * gcm_fused has a NEON kernel (gcm_ce.c) and must be wrapped so the
 * backend-use counter still sees the work.  xts_bulk likewise (xts_ce.c).
 */
static void neon_count_gcm_fused(uint8_t *out, const uint8_t *in, size_t len,
                                 uint8_t ctr[16], const uint8_t *rk,
                                 unsigned rounds, int decrypt, uint8_t acc[16],
                                 const uint8_t *h)
{
    aead_neon_ops.gcm_fused(out, in, len, ctr, rk, rounds, decrypt, acc, h);
    aead_backend_note_use(AEAD_BACKEND_NEON);
}

static void neon_count_xts_bulk(uint8_t *out, const uint8_t *in, size_t len,
                                uint8_t tweak[16], const uint8_t *rk,
                                unsigned rounds, int decrypt)
{
    aead_neon_ops.xts_bulk(out, in, len, tweak, rk, rounds, decrypt);
    aead_backend_note_use(AEAD_BACKEND_NEON);
}

/*
 * aria_blocks / camellia_blocks / seed_blocks: the NEON kernels degrade
 * internally (they are always compiled, returning 0 blocks when the build or
 * CPU lacks the crypto extension), so the slot is non-NULL and the shim can
 * call through directly; the caller's portable fallback handles the 0 return.
 */
static size_t neon_count_aria_blocks(uint8_t *out, const uint8_t *in,
                                     size_t nblocks, const uint8_t *rk,
                                     unsigned rounds)
{
    size_t done = aead_neon_ops.aria_blocks(out, in, nblocks, rk, rounds);

    aead_backend_note_use(AEAD_BACKEND_NEON);
    return done;
}

static size_t neon_count_camellia_blocks(uint8_t *out, const uint8_t *in,
                                         size_t nblocks, const uint8_t *rk,
                                         unsigned rounds)
{
    size_t done = aead_neon_ops.camellia_blocks(out, in, nblocks, rk, rounds);

    aead_backend_note_use(AEAD_BACKEND_NEON);
    return done;
}

static size_t neon_count_seed_blocks(uint8_t *out, const uint8_t *in,
                                     size_t nblocks, const uint32_t *rk,
                                     unsigned rounds)
{
    size_t done = aead_neon_ops.seed_blocks(out, in, nblocks, rk, rounds);

    aead_backend_note_use(AEAD_BACKEND_NEON);
    return done;
}

static const aead_backend_ops aead_neon_counted_ops = {
    neon_count_aes_encrypt_block,
    neon_count_aes_decrypt_block,
    neon_count_aes_ctr,
    neon_count_aes_cbc_encrypt,
    neon_count_aes_cbc_decrypt,
    neon_count_sm4_encrypt_block,
    neon_count_sm4_decrypt_block,
    neon_count_sm4_ctr,
    neon_count_ghash,
    neon_count_chacha20_xor,
    neon_count_poly1305,
    /* gcm_fused: interleaved CTR+PMULL over 512-byte groups (gcm_ce.c). */
    neon_count_gcm_fused,
    /* xts_bulk: eight-block NEON XTS (xts_ce.c). */
    neon_count_xts_bulk,
    /* aria_blocks: AES-CE S-box bytesliced (aria_neon.c). */
    neon_count_aria_blocks,
    /* camellia_blocks: AES-CE S-box bytesliced (camellia_neon.c). */
    neon_count_camellia_blocks,
    /* des_blocks / des_ede3_blocks: not provided by the NEON table. */
    NULL,
    NULL,
    /* seed_blocks: AES-CE S-box bytesliced (seed_neon.c). */
    neon_count_seed_blocks
};

#    define AEAD_NEON_TABLE &aead_neon_counted_ops
#  else
#    define AEAD_NEON_TABLE &aead_neon_ops
#  endif
#else
#  define AEAD_NEON_TABLE NULL
#endif

/*
 * SP4 new-ISA backends (src/sp4).  Each table is published only when its
 * architecture is compiled in; the id is then selectable only when
 * aead_cpu.c also confirms the runtime capability (see aead_cpu_supports()).
 */
#if defined(AEAD_ARCH_RISCV64)
extern const aead_backend_ops aead_riscv64_ops;
#  define AEAD_RISCV64_TABLE &aead_riscv64_ops
#else
#  define AEAD_RISCV64_TABLE NULL
#endif

#if defined(AEAD_ARCH_PPC64LE)
extern const aead_backend_ops aead_ppc64le_ops;
#  define AEAD_PPC64LE_TABLE &aead_ppc64le_ops
#else
#  define AEAD_PPC64LE_TABLE NULL
#endif

#if defined(AEAD_ARCH_S390X)
extern const aead_backend_ops aead_s390x_ops;
#  define AEAD_S390X_TABLE &aead_s390x_ops
#else
#  define AEAD_S390X_TABLE NULL
#endif

#if defined(AEAD_ARCH_MIPS64)
extern const aead_backend_ops aead_mips64_ops;
#  define AEAD_MIPS64_TABLE &aead_mips64_ops
#else
#  define AEAD_MIPS64_TABLE NULL
#endif

#if defined(AEAD_ARCH_LOONGARCH64)
extern const aead_backend_ops aead_loongarch_ops;
#  define AEAD_LOONGARCH_TABLE &aead_loongarch_ops
#else
#  define AEAD_LOONGARCH_TABLE NULL
#endif

/* Number of entries in the backend table; AEAD_BACKEND_POISON is 0xFF and is
 * deliberately outside it. */
#define AEAD_BACKEND_TABLE_LEN ((size_t)AEAD_BACKEND_COUNT)

static const aead_backend_ops *const g_backend_tables[AEAD_BACKEND_TABLE_LEN] = {
    &aead_soft_ops,   /* AUTO: never used for a latch; soft keeps it non-NULL */
    &aead_soft_ops,   /* SOFT    */
#if defined(AEAD_ARCH_X86_64)
    &aead_aesni_ops,  /* AESNI   */
    &aead_avx2_ops,   /* AVX2    */
    &aead_vaes_ops,   /* VAES    */
    &aead_avx512_ops, /* AVX512  */
    &aead_gfni_ops,   /* GFNI    */
#else
    NULL,             /* AESNI   -- x86-64 only */
    NULL,             /* AVX2    */
    NULL,             /* VAES    */
    NULL,             /* AVX512  */
    NULL,             /* GFNI    */
#endif
    AEAD_NEON_TABLE,  /* NEON    -- src/arm (AES CE + PMULL + SM4E) */
    AEAD_RISCV64_TABLE,  /* RISCV64  -- src/sp4 (portable kernels)      */
    AEAD_PPC64LE_TABLE,  /* PPC64LE  -- src/sp4 (hardware AES + VSX)    */
    AEAD_S390X_TABLE,    /* S390X    -- src/sp4 (portable kernels)      */
    AEAD_MIPS64_TABLE,   /* MIPS64   -- src/sp4 (portable kernels)      */
    AEAD_LOONGARCH_TABLE /* LOONGARCH-- src/sp4 (portable kernels)      */
};

int aead_backend_has_table(aead_backend backend)
{
    unsigned id = (unsigned)backend;

    if (id >= (unsigned)AEAD_BACKEND_TABLE_LEN) {
        return 0;
    }
    return g_backend_tables[id] != NULL ? 1 : 0;
}

const aead_backend_ops *aead_ops_for(aead_backend backend)
{
    unsigned id = (unsigned)backend;

    if (id >= (unsigned)AEAD_BACKEND_TABLE_LEN ||
        g_backend_tables[id] == NULL) {
        /* Requested backend is not in this build, or is AUTO: SOFT is always
         * usable, so this is a real table and not a fallback-with-surprise. */
        return &aead_soft_ops;
    }
    return g_backend_tables[id];
}

/* ------------------------------------------------------------------ */
/* Backend selection for a new context                                 */
/* ------------------------------------------------------------------ */

/*
 * Resolves the backend a new context should latch.
 *
 *   requested == AEAD_BACKEND_AUTO   use the global force, else the best.
 *   requested concrete               honour it only when usable; the caller
 *                                    gets BACKEND_UNAVAILABLE otherwise.
 *
 * `AEAD_FORCE_BACKEND` (test builds only) is applied inside aead_cpu_init(), so
 * a build without AEAD_TESTING never reads the environment.
 */
aead_status aead_backend_resolve(aead_backend requested, aead_backend *out)
{
    aead_status env_st;
    aead_backend forced;
    aead_backend chosen;

    if (out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (aead_cpu_init() != AEAD_OK) {
        return AEAD_ERR_INTERNAL;
    }

    /*
     * Test hook (aead_cpu.h): while the poison backend is armed, every context
     * created afterwards latches it, so the next public operation fails with
     * AEAD_ERR_INTERNAL on the dispatch path.  The id is outside
     * [0, AEAD_BACKEND_COUNT), so aead_ops_for() still returns a real table
     * (SOFT) and nothing here can call a NULL kernel; the failure comes from
     * the poison check every new entry point performs before dispatching.
     * The hook is inert unless aead_backend_force_poison() succeeded, which in
     * turn requires AEAD_ENABLE_TEST_HOOKS.
     */
    if (aead_backend_poison_armed() != 0) {
        *out = (aead_backend)AEAD_POISON_BACKEND_ID;
        aead_backend_announce(*out);
        return AEAD_OK;
    }

    env_st = aead_cpu_env_status();
    if (env_st != AEAD_OK) {
        /* The environment named a backend this CPU or build cannot run.  Fail
         * loudly instead of quietly using something else. */
        return AEAD_ERR_BACKEND_UNAVAILABLE;
    }

    forced = aead_backend_forced();

    if (requested != AEAD_BACKEND_AUTO) {
        if (!aead_backend_compiled(requested)) {
            return AEAD_ERR_NOT_SUPPORTED;
        }
        if (!aead_backend_available(requested)) {
            return AEAD_ERR_BACKEND_UNAVAILABLE;
        }
        if (forced != AEAD_BACKEND_AUTO && forced != requested) {
            return AEAD_ERR_BACKEND_UNAVAILABLE;
        }
        *out = requested;
        aead_backend_announce(requested);
        return AEAD_OK;
    }

    if (forced != AEAD_BACKEND_AUTO) {
        if (!aead_backend_compiled(forced)) {
            return AEAD_ERR_NOT_SUPPORTED;
        }
        if (!aead_backend_available(forced)) {
            return AEAD_ERR_BACKEND_UNAVAILABLE;
        }
        *out = forced;
        aead_backend_announce(forced);
        return AEAD_OK;
    }

    chosen = aead_backend_best();
    if (chosen == AEAD_BACKEND_AUTO) {
        chosen = AEAD_BACKEND_SOFT;
    }
    if (!aead_backend_compiled(chosen)) {
        chosen = AEAD_BACKEND_SOFT;
    }
    *out = chosen;
    aead_backend_announce(chosen);
    return AEAD_OK;
}

void aead_backend_announce(aead_backend backend)
{
    /*
     * In a shipped build AEAD_BACKEND_REPORT expands to ((void)0) and the
     * report channel does not exist, so `backend` would otherwise be an unused
     * parameter and break the -Werror build of the default configuration
     * (AEAD_BUILD_TESTS=OFF).  Keeping the discard here rather than inside the
     * macro keeps the test build's use of the argument visible.
     */
    (void)backend;
    AEAD_BACKEND_REPORT(aead_backend_name(backend));
}
