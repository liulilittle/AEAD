/*
 * digest_api.c -- generic digest/XOF dispatch, metadata and streaming state
 * machines.
 *
 * One 512-byte context carries every supported algorithm.  The implementation
 * id is chosen once at init(), gated by aead_cpu_has(), and stored in the
 * private header; update/final never execute an instruction the CPU lacks.
 * AEAD_DIGEST_BACKEND=soft|shani|avx2|avx512 pins the choice for testing.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_digest_internal.h"
#include "../core/aead_atomic.h"
#include "../core/aead_ascon_internal.h"

#include <aead/aead_cpu.h>

#if defined(AEAD_ARCH_X86_64)
#  include "../x86/aead_x86_digest_internal.h"
#  include "../core/aead_md5_avx2_internal.h"
#endif
#if defined(AEAD_ARCH_ARM64)
#  include "../arm/aead_arm_digest_internal.h"
#endif

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Algorithm metadata                                                  */
/* ------------------------------------------------------------------ */

typedef struct aead_digest_info {
    const char *name;
    uint16_t out_bytes;
    uint16_t block_bytes;   /* compression block or sponge rate */
    uint8_t  is_xof;
    uint8_t  is_legacy;
} aead_digest_info;

static const aead_digest_info aead_digest_tab[AEAD_DIGEST_COUNT] = {
    { "none",        0u,   0u, 0u, 0u },
    { "MD5",        16u,  64u, 0u, 1u },
    { "SHA-1",      20u,  64u, 0u, 1u },
    { "SHA-224",    28u,  64u, 0u, 0u },
    { "SHA-256",    32u,  64u, 0u, 0u },
    { "SHA-384",    48u, 128u, 0u, 0u },
    { "SHA-512",    64u, 128u, 0u, 0u },
    { "SHA-512/224", 28u, 128u, 0u, 0u },
    { "SHA-512/256", 32u, 128u, 0u, 0u },
    { "SHA3-224",   28u, 144u, 0u, 0u },
    { "SHA3-256",   32u, 136u, 0u, 0u },
    { "SHA3-384",   48u, 104u, 0u, 0u },
    { "SHA3-512",   64u,  72u, 0u, 0u },
    { "SHAKE128",    0u, 168u, 1u, 0u },
    { "SHAKE256",    0u, 136u, 1u, 0u },
    { "BLAKE2b",    64u, 128u, 0u, 0u },
    { "BLAKE2s",    32u,  64u, 0u, 0u },
    { "SM3",        32u,  64u, 0u, 0u },
    { "Ascon-Hash256", 32u, 8u, 0u, 0u }
};

static int aead_digest_alg_valid(aead_digest_alg alg)
{
    return (int)alg > (int)AEAD_DIGEST_NONE
        && (int)alg < (int)AEAD_DIGEST_COUNT;
}

size_t aead_digest_out_bytes(aead_digest_alg alg)
{
    if (!aead_digest_alg_valid(alg)) {
        return 0u;
    }
    return (size_t)aead_digest_tab[alg].out_bytes;
}

size_t aead_digest_block_bytes(aead_digest_alg alg)
{
    if (!aead_digest_alg_valid(alg)) {
        return 0u;
    }
    return (size_t)aead_digest_tab[alg].block_bytes;
}

const char *aead_digest_name(aead_digest_alg alg)
{
    if (alg == AEAD_DIGEST_NONE) {
        return "none";
    }
    if (!aead_digest_alg_valid(alg)) {
        return "unknown";
    }
    return aead_digest_tab[alg].name;
}

int aead_digest_is_legacy(aead_digest_alg alg)
{
    if (!aead_digest_alg_valid(alg)) {
        return 0;
    }
    return (int)aead_digest_tab[alg].is_legacy;
}

/* ------------------------------------------------------------------ */
/* Implementation selection                                            */
/* ------------------------------------------------------------------ */

static int aead_digest_impl_supported(aead_digest_alg alg, unsigned impl)
{
    if (impl == AEAD_DIGEST_IMPL_SOFT) {
        return 1;
    }
#if defined(AEAD_ARCH_ARM64)
    if (impl == AEAD_DIGEST_IMPL_ARMCE) {
        switch (alg) {
        case AEAD_DIGEST_SHA1:
        case AEAD_DIGEST_SHA224:
        case AEAD_DIGEST_SHA256:
            return aead_arm_has_sha2();
        case AEAD_DIGEST_SHA384:
        case AEAD_DIGEST_SHA512:
        case AEAD_DIGEST_SHA512_224:
        case AEAD_DIGEST_SHA512_256:
            return aead_arm_has_sha512();
        default:
            /* No ARMv8 crypto extension covers MD5, SHA-3, BLAKE2 or SM3.
             * SHA-1 is handled above: it shares FEAT_SHA2 with SHA-224/256
             * and aead_md_blocks() routes it to aead_sha1_ce_blocks(). */
            return 0;
        }
    }
#endif
#if defined(AEAD_ARCH_X86_64)
    if (impl == AEAD_DIGEST_IMPL_SHANI) {
        if (alg != AEAD_DIGEST_SHA1 && alg != AEAD_DIGEST_SHA224
            && alg != AEAD_DIGEST_SHA256) {
            return 0;
        }
        return aead_cpu_has(AEAD_CPU_SHA) != 0;
    }
    if (impl == AEAD_DIGEST_IMPL_AVX2) {
        switch (alg) {
        case AEAD_DIGEST_SHA384:
        case AEAD_DIGEST_SHA512:
        case AEAD_DIGEST_SHA512_224:
        case AEAD_DIGEST_SHA512_256:
            /* sha512_avx2.c is compiled -mbmi -mbmi2: it uses ANDN (BMI1)
             * and RORX (BMI2).  Require the whole set so a CPU that has
             * AVX2 but not BMI2 falls back to the portable kernel instead of
             * trapping on the first block. */
            return aead_cpu_has(AEAD_CPU_AVX2 | AEAD_CPU_BMI
                                | AEAD_CPU_BMI2) != 0;
        default:
            return 0;
        }
    }
    if (impl == AEAD_DIGEST_IMPL_AVX512) {
        if (alg != AEAD_DIGEST_SHA3_224 && alg != AEAD_DIGEST_SHA3_256
            && alg != AEAD_DIGEST_SHA3_384 && alg != AEAD_DIGEST_SHA3_512
            && alg != AEAD_DIGEST_SHAKE128 && alg != AEAD_DIGEST_SHAKE256) {
            return 0;
        }
        return aead_cpu_has(AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL
                            | AEAD_CPU_AVX512BW) != 0;
    }
    if (impl == AEAD_DIGEST_IMPL_BMI) {
        if (alg != AEAD_DIGEST_SHA3_224 && alg != AEAD_DIGEST_SHA3_256
            && alg != AEAD_DIGEST_SHA3_384 && alg != AEAD_DIGEST_SHA3_512
            && alg != AEAD_DIGEST_SHAKE128 && alg != AEAD_DIGEST_SHAKE256) {
            return 0;
        }
        return aead_cpu_has(AEAD_CPU_BMI) != 0;
    }
    if (impl == AEAD_DIGEST_IMPL_MD5_AVX2) {
        /* md5_avx2.c is compiled -mavx2 and uses only AVX2 (no BMI). */
        if (alg != AEAD_DIGEST_MD5) {
            return 0;
        }
        return aead_cpu_has(AEAD_CPU_AVX2) != 0;
    }
    if (impl == AEAD_DIGEST_IMPL_BLAKE2B_AVX2) {
        /* blake2b_avx2.c is compiled -mavx2 and uses only AVX2. */
        if (alg != AEAD_DIGEST_BLAKE2B) {
            return 0;
        }
        return aead_cpu_has(AEAD_CPU_AVX2) != 0;
    }
#else
    (void)alg;
#endif
    return 0;
}

/*
 * Auto policy: newest usable tier wins, with two measured exceptions.
 *
 * SHA-512: the x86 AVX2 kernel (sha512_avx2.c) is selected by auto.  It now
 * uses OpenSSL's round function (BMI2 rorx + BMI1 andn) with the scalar ring
 * schedule, and measures ~398 cyc/block against ~407 for the portable kernel
 * and ~290 for OpenSSL on this host (Zen 4).  It is kept because it is
 * faster than the portable kernel, not because it reaches OpenSSL;
 * AEAD_DIGEST_BACKEND=soft still exposes the portable kernel.
 *
 * The SHA-3 / SHAKE family's AVX-512 kernel stays excluded from auto, by
 * measurement.  Keccak-f[1600] is 1600 bits, so a 512-bit register holds only
 * five of its 25 lanes; rho/pi then costs five VPERMI2Q, five VPERMQ and five
 * masked blends per round, which is more work than the scalar form's constant
 * rotates.  Auto selects the BMI1 kernel (sha3_bmi.c) instead: its ANDN-based
 * chi is ~15-19% faster than the portable permutation and is within ~1.1x of
 * OpenSSL.  AEAD_DIGEST_BACKEND=avx512 still selects the AVX-512 tier, which
 * remains byte-exact (same KAT, same OpenSSL differential groups) and is the
 * right choice when several independent permutations are batched, which the
 * single-stream digest API cannot express but a future multi-buffer API could.
 */
static int aead_digest_auto_skips_avx512(aead_digest_alg alg)
{
    switch (alg) {
    case AEAD_DIGEST_SHA3_224:
    case AEAD_DIGEST_SHA3_256:
    case AEAD_DIGEST_SHA3_384:
    case AEAD_DIGEST_SHA3_512:
    case AEAD_DIGEST_SHAKE128:
    case AEAD_DIGEST_SHAKE256:
        return 1;
    default:
        return 0;
    }
}

static unsigned aead_digest_best_impl(aead_digest_alg alg)
{
    if (!aead_digest_auto_skips_avx512(alg)
        && aead_digest_impl_supported(alg, AEAD_DIGEST_IMPL_AVX512)) {
        return AEAD_DIGEST_IMPL_AVX512;
    }
    if (aead_digest_impl_supported(alg, AEAD_DIGEST_IMPL_SHANI)) {
        return AEAD_DIGEST_IMPL_SHANI;
    }
    /*
     * SHA-512: auto selects the x86 kernel (sha512_avx2.c).  It uses OpenSSL's
     * round function (BMI2 rorx + BMI1 andn) with the scalar ring schedule and
     * measures ~2% faster than the portable kernel on this host (Zen 4), so it
     * is a small real win rather than a neutral wiring-in.  It does not reach
     * OpenSSL (~1.38x); the override path still exposes the portable kernel,
     * and AEAD_DIGEST_BACKEND=soft keeps it.
     */
    if (aead_digest_impl_supported(alg, AEAD_DIGEST_IMPL_AVX2)) {
        return AEAD_DIGEST_IMPL_AVX2;
    }
    /*
     * SHA-3 / SHAKE: the BMI1 kernel (sha3_bmi.c) uses ANDN for the chi step
     * and measures faster than the portable permutation on every BMI-capable
     * host tried; the AVX-512 kernel stays excluded from auto (see the note
     * above) and is still reachable through AEAD_DIGEST_BACKEND=avx512.
     */
    if (aead_digest_impl_supported(alg, AEAD_DIGEST_IMPL_BMI)) {
        return AEAD_DIGEST_IMPL_BMI;
    }
    /*
     * MD5: the x86 AVX2 tier (md5_avx2.c) is selected by auto.  Its rounds stay
     * scalar (MD5 is a serial chain), but the chaining value stays in registers
     * for the whole run and the message words are read straight from the input
     * block, which removes the portable kernel's per-block state round trip and
     * per-block stack wipe.  It measures below the SHA-512 tier on this host.
     */
    if (aead_digest_impl_supported(alg, AEAD_DIGEST_IMPL_MD5_AVX2)) {
        return AEAD_DIGEST_IMPL_MD5_AVX2;
    }
    if (aead_digest_impl_supported(alg, AEAD_DIGEST_IMPL_ARMCE)) {
        return AEAD_DIGEST_IMPL_ARMCE;
    }
    return AEAD_DIGEST_IMPL_SOFT;
}

/*
 * The override is resolved once per process.  Resolving it per call would put
 * getenv() (a linear scan of environ) on the one-shot path.
 *
 * Two variables are honoured, in this order:
 *   AEAD_DIGEST_BACKEND  soft | shani | avx2 | avx512
 *   AEAD_FORCE_BACKEND   the library-wide name, mapped onto the digest set
 *                        (aesni -> shani, vaes -> avx2, gfni -> avx512)
 * The second is what lets the existing qemu matrix drive this layer with the
 * same environment variable it already uses.
 *
 * Both are process-start settings: read at the first digest operation.
 *
 * CONCURRENCY (discover D-2026-10-23-157).  This used to be a bare
 * "if (state == 0) { ...write... state = 1; }", which let two threads that
 * both observed state == 0 resolve simultaneously and write the three globals
 * concurrently.  The writes were non-atomic, so that is a data race in C99 even
 * though both threads compute the same values -- ThreadSanitizer reported it
 * under real contention.  The fix is the same three-state handshake used by
 * aead_cpu_init() and aead_init(): CAS elects ONE resolver, the losers wait for
 * READY, and the result is published by a release store the readers pair with
 * an acquire load.  This keeps the "resolved once" property AND makes it true.
 */
#define AEAD_OVERRIDE_UNRESOLVED 0u
#define AEAD_OVERRIDE_BUSY       1u
#define AEAD_OVERRIDE_READY      2u

static uint32_t g_override_state = AEAD_OVERRIDE_UNRESOLVED;
static int g_override_valid = 0;   /* 1 = an override was requested */
static unsigned g_override_impl = AEAD_DIGEST_IMPL_SOFT;

unsigned aead_digest_override(int *valid)
{
    if (aead_atomic_load_u32(&g_override_state) != AEAD_OVERRIDE_READY) {
        if (aead_atomic_cas_u32(&g_override_state, AEAD_OVERRIDE_UNRESOLVED,
                                AEAD_OVERRIDE_BUSY)) {
            const char *env = getenv("AEAD_DIGEST_BACKEND");
            unsigned want = AEAD_DIGEST_IMPL_SOFT;
            int known = 0;

            if (env == NULL) {
                env = getenv("AEAD_FORCE_BACKEND");
            }
            if (env != NULL) {
                if (strcmp(env, "soft") == 0) {
                    want = AEAD_DIGEST_IMPL_SOFT;
                    known = 1;
                } else if (strcmp(env, "shani") == 0
                           || strcmp(env, "aesni") == 0) {
                    want = AEAD_DIGEST_IMPL_SHANI;
                    known = 1;
                } else if (strcmp(env, "avx2") == 0
                           || strcmp(env, "vaes") == 0) {
                    want = AEAD_DIGEST_IMPL_AVX2;
                    known = 1;
                } else if (strcmp(env, "avx512") == 0
                           || strcmp(env, "gfni") == 0) {
                    want = AEAD_DIGEST_IMPL_AVX512;
                    known = 1;
                } else if (strcmp(env, "bmi") == 0) {
                    want = AEAD_DIGEST_IMPL_BMI;
                    known = 1;
                } else if (strcmp(env, "md5-avx2") == 0) {
                    want = AEAD_DIGEST_IMPL_MD5_AVX2;
                    known = 1;
                } else if (strcmp(env, "blake2b-avx2") == 0) {
                    /* Explicit tier only: never auto-selected.  BLAKE2b is a
                     * serial chain per stream, so this 4-lane bulk kernel
                     * compresses four independent messages in lockstep; it is
                     * reachable here so a batch caller can select it, and
                     * impl_supported() rejects it when the CPU lacks AVX2. */
                    want = AEAD_DIGEST_IMPL_BLAKE2B_AVX2;
                    known = 1;
                } else if (strcmp(env, "armce") == 0
                           || strcmp(env, "arm-ce") == 0
                           || strcmp(env, "neon") == 0) {
                    /* The ARMv8 crypto digest tier.  On a build without
                     * AEAD_ARCH_ARM64 no kernel carries this id, so
                     * aead_digest_impl_supported() rejects it and the request
                     * degrades to the best safe kernel -- the same rule as the
                     * x86 names below. */
                    want = AEAD_DIGEST_IMPL_ARMCE;
                    known = 1;
                }
            }
            g_override_impl = want;
            g_override_valid = known;
            /* Publish: everything written above is visible to a thread that
             * observes READY through the acquire load below. */
            aead_atomic_store_u32(&g_override_state, AEAD_OVERRIDE_READY);
        } else {
            /* Another thread is resolving.  The window is two getenv() calls
             * and four strcmp()s, so a bounded spin is enough and needs no
             * lock -- the same reasoning as aead_cpu_init(). */
            while (aead_atomic_load_u32(&g_override_state)
                   != AEAD_OVERRIDE_READY) {
                /* nothing */
            }
        }
    }
    *valid = g_override_valid;
    return g_override_impl;
}

unsigned aead_digest_pick_impl(aead_digest_alg alg)
{
    int valid = 0;
    unsigned want;

    if (!aead_digest_alg_valid(alg)) {
        return AEAD_DIGEST_IMPL_SOFT;
    }
    want = aead_digest_override(&valid);
    if (valid != 0) {
        /* "avx2" names the AVX2 tier of the algorithm, not the SHA-512 kernel
         * specifically: for MD5 that tier carries its own id. */
        if (want == AEAD_DIGEST_IMPL_AVX2
            && aead_digest_impl_supported(alg, AEAD_DIGEST_IMPL_MD5_AVX2)) {
            return AEAD_DIGEST_IMPL_MD5_AVX2;
        }
        if (aead_digest_impl_supported(alg, want)) {
            return want;
        }
        /* A request the CPU cannot run degrades to the best safe kernel. */
        return aead_digest_best_impl(alg);
    }
    return aead_digest_best_impl(alg);
}

const char *aead_digest_impl_name(unsigned impl)
{
    switch (impl) {
    case AEAD_DIGEST_IMPL_SOFT:   return "soft";
    case AEAD_DIGEST_IMPL_SHANI:  return "shani";
    case AEAD_DIGEST_IMPL_AVX2:   return "avx2";
    case AEAD_DIGEST_IMPL_AVX512: return "avx512";
    case AEAD_DIGEST_IMPL_BMI:    return "bmi";
    case AEAD_DIGEST_IMPL_ARMCE:  return "armce";
    case AEAD_DIGEST_IMPL_MD5_AVX2:    return "md5-avx2";
    case AEAD_DIGEST_IMPL_BLAKE2B_AVX2: return "blake2b-avx2";
    default:                      return "unknown";
    }
}

/* ------------------------------------------------------------------ */
/* Wipe                                                                */
/* ------------------------------------------------------------------ */

/*
 * aead_secure_zero() is a volatile byte-at-a-time loop.  For a 512-byte
 * context that is more work than compressing a block, and it is on the
 * one-shot path.  Word-sized volatile stores are equally un-elidable (each
 * store is observable) but eight times fewer.  The tail is byte-wise because
 * no digest payload length is guaranteed to be a multiple of 8.
 */
static void aead_digest_wipe(void *ptr, size_t len)
{
    volatile uint64_t *w = (volatile uint64_t *)ptr;
    volatile uint8_t *b = (volatile uint8_t *)ptr;
    size_t nwords = len / 8u;
    size_t i;

    for (i = 0u; i < nwords; i++) {
        w[i] = 0u;
    }
    for (i = nwords * 8u; i < len; i++) {
        b[i] = 0u;
    }
}

/* Number of context bytes that can hold state for `alg` (header included). */
static size_t aead_digest_used_bytes(aead_digest_alg alg)
{
    switch (alg) {
    case AEAD_DIGEST_MD5:        return AEAD_MD5_END;
    case AEAD_DIGEST_SHA1:       return AEAD_SHA1_END;
    case AEAD_DIGEST_SHA224:
    case AEAD_DIGEST_SHA256:     return AEAD_SHA256_END;
    case AEAD_DIGEST_SHA384:
    case AEAD_DIGEST_SHA512:
    case AEAD_DIGEST_SHA512_224:
    case AEAD_DIGEST_SHA512_256: return AEAD_SHA512_END;
    case AEAD_DIGEST_SHA3_224:
    case AEAD_DIGEST_SHA3_256:
    case AEAD_DIGEST_SHA3_384:
    case AEAD_DIGEST_SHA3_512:
    case AEAD_DIGEST_SHAKE128:
    case AEAD_DIGEST_SHAKE256:   return AEAD_KECCAK_END;
    case AEAD_DIGEST_BLAKE2B:
    case AEAD_DIGEST_BLAKE2S:    return AEAD_BLAKE2_END;
    case AEAD_DIGEST_SM3:        return AEAD_SM3_END;
    case AEAD_DIGEST_ASCON_HASH256: return AEAD_ASCON_HASH_END;
    default:                     return AEAD_DIGEST_CTX_BYTES;
    }
}

/* ------------------------------------------------------------------ */
/* Header helpers                                                      */
/* ------------------------------------------------------------------ */

static aead_digest_hdr *aead_digest_hdr_of(void *ctx)
{
    return (aead_digest_hdr *)ctx;
}

static int aead_digest_hdr_valid(const void *ctx)
{
    const aead_digest_hdr *h;

    if (ctx == NULL) {
        return 0;
    }
    h = (const aead_digest_hdr *)ctx;
    return h->magic == AEAD_DIGEST_MAGIC
        && aead_digest_alg_valid((aead_digest_alg)h->alg)
        && (h->kind == 1u || h->kind == 2u);
}

/* ------------------------------------------------------------------ */
/* Merkle-Damgard helper (MD5 / SHA-1 / SHA-256 / SHA-512 families)    */
/* ------------------------------------------------------------------ */

typedef void (*aead_md_compress_fn)(unsigned impl, uint8_t *state,
                                    const uint8_t *block);

/* Family id for the multi-block helper (avoids a function pointer per
 * algorithm while still letting the hot loop amortise the state conversion). */
#define AEAD_MD_FAM_MD5    1u
#define AEAD_MD_FAM_SHA1   2u
#define AEAD_MD_FAM_SHA256 3u
#define AEAD_MD_FAM_SHA512 4u
#define AEAD_MD_FAM_SM3    5u

typedef struct aead_md_desc {
    size_t block;
    size_t out_bytes;
    size_t off_state;
    size_t off_count;
    size_t off_buf;
    size_t count_bytes;   /* 8, or 16 for SHA-512's 128-bit length */
    int    count_le;      /* MD5 only */
    int    state_le;      /* MD5 only */
    unsigned family;
    aead_md_compress_fn compress;
} aead_md_desc;

static void aead_md5_compress_impl(unsigned impl, uint8_t *st,
                                   const uint8_t *blk)
{
    uint32_t s[4];
    unsigned i;

    (void)impl;
    for (i = 0u; i < 4u; i++) {
        s[i] = aead_load_le32(st + 4u * i);
    }
    aead_md5_compress(s, blk);
    for (i = 0u; i < 4u; i++) {
        aead_store_le32(st + 4u * i, s[i]);
    }
}

static void aead_sha1_compress_impl(unsigned impl, uint8_t *st,
                                    const uint8_t *blk)
{
    uint32_t s[5];
    unsigned i;

    for (i = 0u; i < 5u; i++) {
        s[i] = aead_load_be32(st + 4u * i);
    }
#if defined(AEAD_ARCH_X86_64)
    if (impl == AEAD_DIGEST_IMPL_SHANI) {
        aead_sha1_shani_compress(s, blk);
    } else {
        aead_sha1_compress(s, blk);
    }
#elif defined(AEAD_ARCH_ARM64)
    if (impl == AEAD_DIGEST_IMPL_ARMCE) {
        aead_sha1_ce_compress(s, blk);
    } else {
        aead_sha1_compress(s, blk);
    }
#else
    (void)impl;
    aead_sha1_compress(s, blk);
#endif
    for (i = 0u; i < 5u; i++) {
        aead_store_be32(st + 4u * i, s[i]);
    }
}

static void aead_sha256_compress_impl(unsigned impl, uint8_t *st,
                                      const uint8_t *blk)
{
    uint32_t s[8];
    unsigned i;

    for (i = 0u; i < 8u; i++) {
        s[i] = aead_load_be32(st + 4u * i);
    }
#if defined(AEAD_ARCH_X86_64)
    if (impl == AEAD_DIGEST_IMPL_SHANI) {
        aead_sha256_shani_compress(s, blk);
    } else {
        aead_sha256_compress(s, blk);
    }
#elif defined(AEAD_ARCH_ARM64)
    if (impl == AEAD_DIGEST_IMPL_ARMCE) {
        aead_sha256_ce_compress(s, blk);
    } else {
        aead_sha256_compress(s, blk);
    }
#else
    (void)impl;
    aead_sha256_compress(s, blk);
#endif
    for (i = 0u; i < 8u; i++) {
        aead_store_be32(st + 4u * i, s[i]);
    }
}

/* ------------------------------------------------------------------ */
/* SM3 (GB/T 32905-2016, GM/T 0004-2012)                               */
/* ------------------------------------------------------------------ */

/*
 * SM3 has no accelerated tier in this library (there is no x86 SM3 extension
 * in any shipping CPU), so the kernel lives here next to the other portable
 * compression functions and always runs with impl == SOFT.
 *
 * ROTL(Tj, j) uses the *round number* j, which reaches 63, so the shift count
 * must be reduced modulo 32.  This is the single most common SM3 bug.
 */
#define AEAD_SM3_T0 0x79cc4519u   /* rounds 0..15  */
#define AEAD_SM3_T1 0x7a879d8au   /* rounds 16..63 */

static uint32_t aead_sm3_rotl(uint32_t x, unsigned n)
{
    unsigned r = n & 31u;

    if (r == 0u) {
        return x;
    }
    return (x << r) | (x >> (32u - r));
}

static uint32_t aead_sm3_p0(uint32_t x)
{
    return x ^ aead_sm3_rotl(x, 9u) ^ aead_sm3_rotl(x, 17u);
}

static uint32_t aead_sm3_p1(uint32_t x)
{
    return x ^ aead_sm3_rotl(x, 15u) ^ aead_sm3_rotl(x, 23u);
}

static uint32_t aead_sm3_ff(unsigned j, uint32_t x, uint32_t y, uint32_t z)
{
    if (j < 16u) {
        return x ^ y ^ z;
    }
    return (x & y) | (x & z) | (y & z);
}

static uint32_t aead_sm3_gg(unsigned j, uint32_t x, uint32_t y, uint32_t z)
{
    if (j < 16u) {
        return x ^ y ^ z;
    }
    return (x & y) | (~x & z);
}

/* Expand `block` into both schedules and run the 64 rounds over `v`. */
static void aead_sm3_rounds(uint32_t v[8], const uint8_t block[64],
                            uint32_t w[68], uint32_t w1[64])
{
    uint32_t a;
    uint32_t b;
    uint32_t c;
    uint32_t d;
    uint32_t e;
    uint32_t f;
    uint32_t g;
    uint32_t h;
    unsigned j;

    for (j = 0u; j < 16u; j++) {
        w[j] = aead_load_be32(block + 4u * j);
    }
    for (j = 16u; j < 68u; j++) {
        w[j] = aead_sm3_p1(w[j - 16u] ^ w[j - 9u]
                           ^ aead_sm3_rotl(w[j - 3u], 15u))
             ^ aead_sm3_rotl(w[j - 13u], 7u)
             ^ w[j - 6u];
    }
    for (j = 0u; j < 64u; j++) {
        w1[j] = w[j] ^ w[j + 4u];
    }

    a = v[0];
    b = v[1];
    c = v[2];
    d = v[3];
    e = v[4];
    f = v[5];
    g = v[6];
    h = v[7];

    for (j = 0u; j < 64u; j++) {
        uint32_t tj = (j < 16u) ? AEAD_SM3_T0 : AEAD_SM3_T1;
        uint32_t a12 = aead_sm3_rotl(a, 12u);
        uint32_t ss1 = aead_sm3_rotl(a12 + e + aead_sm3_rotl(tj, j), 7u);
        uint32_t ss2 = ss1 ^ a12;
        uint32_t tt1 = aead_sm3_ff(j, a, b, c) + d + ss2 + w1[j];
        uint32_t tt2 = aead_sm3_gg(j, e, f, g) + h + ss1 + w[j];

        d = c;
        c = aead_sm3_rotl(b, 9u);
        b = a;
        a = tt1;
        h = g;
        g = aead_sm3_rotl(f, 19u);
        f = e;
        e = aead_sm3_p0(tt2);
    }

    v[0] ^= a;
    v[1] ^= b;
    v[2] ^= c;
    v[3] ^= d;
    v[4] ^= e;
    v[5] ^= f;
    v[6] ^= g;
    v[7] ^= h;
}

void aead_sm3_compress(uint32_t state[8], const uint8_t block[64])
{
    uint32_t w[68];
    uint32_t w1[64];

    aead_sm3_rounds(state, block, w, w1);
    aead_secure_zero(w, sizeof(w));
    aead_secure_zero(w1, sizeof(w1));
}

static void aead_sm3_compress_bulk(uint32_t state[8], const uint8_t *data,
                                   size_t nblocks)
{
    uint32_t w[68];
    uint32_t w1[64];
    size_t b;

    for (b = 0u; b < nblocks; b++) {
        aead_sm3_rounds(state, data + 64u * b, w, w1);
    }
    aead_secure_zero(w, sizeof(w));
    aead_secure_zero(w1, sizeof(w1));
}

static void aead_sm3_compress_impl(unsigned impl, uint8_t *st,
                                   const uint8_t *blk)
{
    uint32_t s[8];
    unsigned i;

    (void)impl;
    for (i = 0u; i < 8u; i++) {
        s[i] = aead_load_be32(st + 4u * i);
    }
    aead_sm3_compress(s, blk);
    for (i = 0u; i < 8u; i++) {
        aead_store_be32(st + 4u * i, s[i]);
    }
    aead_secure_zero(s, sizeof(s));
}

/* ------------------------------------------------------------------ */
/* Ascon-Hash256 (NIST SP 800-232 final, August 2025)                  */
/* ------------------------------------------------------------------ */

/*
 * PARAMETER SET, NOT THE CAESAR ONE
 *   Section 5.1 fixes the rate at 64 bits and the capacity at 256 bits, applies
 *   Ascon-p[12] in initialisation, after every absorbed block and in every
 *   squeezing step, and takes the 256-bit digest as H0 || H1 || H2 || H3 with
 *   Hi = S[0:63] read as a little-endian 64-bit word (section 4.1).  The IV is
 *   Table 14's 0x0000080100cc0002.  Padding is Algorithm 2's one-then-zeroes,
 *   which for the byte representation is a 0x01 in the first free byte, and a
 *   message whose length is a multiple of 64 bits still absorbs one whole
 *   padded block (Algorithm 5's Mn exists even when the parsed tail is empty).
 *
 *   The permutation itself is shared with Ascon-AEAD128 through
 *   ../core/aead_ascon_internal.h: same p[12], one implementation.
 *
 *   No accelerated tier exists for Ascon here; the kernel always runs with
 *   impl == AEAD_DIGEST_IMPL_SOFT.
 */

#define AEAD_ASCON_HASH_RATE 8u    /* bytes, SP 800-232 Table 13: r/8 = 8   */
#define AEAD_ASCON_HASH_OUT  32u   /* bits 256, four 64-bit little-endian   */

/*
 * SP 800-232 Table 13/14 IV, assembled from its fields (variant 2 = hash,
 * a = 12, b = 12, t = 256, r/8 = 8) so the value cannot be copied wrong.  The
 * static assertion below pins it to Table 14's hexadecimal integer.
 */
#define AEAD_ASCON_HASH256_IV                                                \
    (((uint64_t)2u << 0) | ((uint64_t)12u << 16) | ((uint64_t)12u << 20)      \
     | ((uint64_t)256u << 24) | ((uint64_t)AEAD_ASCON_HASH_RATE << 40))

AEAD_STATIC_ASSERT(AEAD_ASCON_HASH256_IV == 0x0000080100cc0002ull,
                   ascon_hash256_iv);

/* Load the state words and the byte position inside the current rate block. */
static void aead_ascon_hash_load(uint64_t x[5], uint64_t *pos,
                                 const uint8_t *p)
{
    unsigned i;

    for (i = 0u; i < 5u; i++) {
        x[i] = aead_load_le64(p + AEAD_ASCON_HASH_OFF_STATE + 8u * i);
    }
    *pos = aead_load_le64(p + AEAD_ASCON_HASH_OFF_POS);
}

static void aead_ascon_hash_store(const uint64_t x[5], uint64_t pos,
                                  uint8_t *p)
{
    unsigned i;

    for (i = 0u; i < 5u; i++) {
        aead_store_le64(p + AEAD_ASCON_HASH_OFF_STATE + 8u * i, x[i]);
    }
    aead_store_le64(p + AEAD_ASCON_HASH_OFF_POS, pos);
}

static void aead_ascon_hash_init_payload(uint8_t *p)
{
    uint64_t x[5];
    unsigned i;

    /* Section 5.1: S <- Ascon-p[12](IV || 0^256), then absorb. */
    x[0] = AEAD_ASCON_HASH256_IV;
    for (i = 1u; i < 5u; i++) {
        x[i] = 0u;
    }
    aead_ascon_p12(x);
    aead_ascon_hash_store(x, 0u, p);
    aead_secure_zero(x, sizeof(x));
}

/*
 * Absorb `len` bytes.  A rate block is XORed into x[0] and permuted as soon as
 * it is full, which reproduces Algorithm 5's "S ^= Mi; S = p[12](S)" for every
 * full block: when the message ends on a block boundary the permutation has
 * already happened, and the digest then absorbs the extra padded block.
 */
static aead_status aead_ascon_hash_update(aead_digest_hdr *h, uint8_t *p,
                                          const uint8_t *data, size_t len)
{
    uint64_t x[5];
    uint64_t pos;
    size_t i;

    if (!aead_digest_hdr_valid(p)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (h->state != (uint8_t)AEAD_DIGEST_STATE_ABSORB) {
        return AEAD_ERR_STATE;
    }
    if (data == NULL && len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }

    aead_ascon_hash_load(x, &pos, p);

    /* Finish a partially filled block first (at most 7 bytes). */
    while (len != 0u && pos != (uint64_t)AEAD_ASCON_HASH_RATE) {
        x[0] ^= (uint64_t)(*data) << (8u * (unsigned)pos);
        data++;
        len--;
        pos++;
    }
    if (pos == (uint64_t)AEAD_ASCON_HASH_RATE) {
        aead_ascon_p12(x);
        pos = 0u;
    }

    /* Whole blocks straight out of the input, one permutation each. */
    while (len >= (size_t)AEAD_ASCON_HASH_RATE) {
        x[0] ^= aead_load_le64(data);
        aead_ascon_p12(x);
        data += (size_t)AEAD_ASCON_HASH_RATE;
        len -= (size_t)AEAD_ASCON_HASH_RATE;
    }

    /* Start the next block: the remaining bytes stay in the state and are
     * completed by the padding byte at final(). */
    if (len != 0u) {
        for (i = 0u; i < len; i++) {
            x[0] ^= (uint64_t)data[i] << (8u * (unsigned)i);
        }
        pos = (uint64_t)len;
    }

    aead_ascon_hash_store(x, pos, p);
    aead_secure_zero(x, sizeof(x));
    return AEAD_OK;
}

/*
 * Pad the tail, absorb it with p[12], then squeeze four rate blocks with a
 * permutation between them (Algorithm 5 lines "S ^= Mn; S = p[12](S)" and the
 * squeeze loop).
 */
static void aead_ascon_hash_final(aead_digest_hdr *h, uint8_t *p, uint8_t *out)
{
    uint64_t x[5];
    uint64_t pos;
    unsigned i;

    (void)h;
    aead_ascon_hash_load(x, &pos, p);

    /* pos < 8 by construction: update() permutes as soon as a block is full.
     * The mask keeps a corrupted context from shifting by 64, which would be
     * undefined behaviour rather than a wrong digest. */
    x[0] ^= (uint64_t)0x01u << (8u * (unsigned)(pos & 7u));
    aead_ascon_p12(x);

    for (i = 0u; i < (unsigned)(AEAD_ASCON_HASH_OUT / 8u); i++) {
        if (i != 0u) {
            aead_ascon_p12(x);
        }
        aead_store_le64(out + 8u * i, x[0]);
    }

    aead_secure_zero(x, sizeof(x));
}

static void aead_sha512_compress_impl(unsigned impl, uint8_t *st,
                                      const uint8_t *blk)
{
    uint64_t s[8];
    unsigned i;

    for (i = 0u; i < 8u; i++) {
        s[i] = aead_load_be64(st + 8u * i);
    }
#if defined(AEAD_ARCH_X86_64)
    if (impl == AEAD_DIGEST_IMPL_AVX2) {
        aead_sha512_avx2_compress(s, blk);
    } else {
        aead_sha512_compress(s, blk);
    }
#elif defined(AEAD_ARCH_ARM64)
    if (impl == AEAD_DIGEST_IMPL_ARMCE) {
        aead_sha512_ce_compress(s, blk);
    } else {
        aead_sha512_compress(s, blk);
    }
#else
    (void)impl;
    aead_sha512_compress(s, blk);
#endif
    for (i = 0u; i < 8u; i++) {
        aead_store_be64(st + 8u * i, s[i]);
    }
}

/*
 * Compress `nblocks` contiguous blocks.  The state is loaded once and stored
 * once; the per-block entry points above are kept for finalisation and for the
 * self-tests, but bulk update() goes through here.  On SHA-NI the accelerated
 * kernel has its own byte-state entry point, so the conversion happens once
 * for the whole run instead of once per 64 bytes.
 */
static void aead_md_blocks(const aead_md_desc *d, unsigned impl,
                           uint8_t *st, const uint8_t *data, size_t nblocks)
{
    if (nblocks == 0u) {
        return;
    }
#if defined(AEAD_ARCH_X86_64)
    if (impl == AEAD_DIGEST_IMPL_SHANI && d->family == AEAD_MD_FAM_SHA1) {
        aead_sha1_shani_blocks(st, data, nblocks);
        return;
    }
    if (impl == AEAD_DIGEST_IMPL_SHANI && d->family == AEAD_MD_FAM_SHA256) {
        aead_sha256_shani_blocks(st, data, nblocks);
        return;
    }
    if (impl == AEAD_DIGEST_IMPL_AVX2 && d->family == AEAD_MD_FAM_SHA512) {
        aead_sha512_avx2_blocks(st, data, nblocks);
        return;
    }
#endif
#if defined(AEAD_ARCH_ARM64)
    if (impl == AEAD_DIGEST_IMPL_ARMCE && d->family == AEAD_MD_FAM_SHA1) {
        uint32_t s[5];
        unsigned i;

        for (i = 0u; i < 5u; i++) {
            s[i] = aead_load_be32(st + 4u * i);
        }
        aead_sha1_ce_blocks(s, data, nblocks);
        for (i = 0u; i < 5u; i++) {
            aead_store_be32(st + 4u * i, s[i]);
        }
        aead_secure_zero(s, sizeof(s));
        return;
    }
    if (impl == AEAD_DIGEST_IMPL_ARMCE && d->family == AEAD_MD_FAM_SHA256) {
        uint32_t s[8];
        unsigned i;

        for (i = 0u; i < 8u; i++) {
            s[i] = aead_load_be32(st + 4u * i);
        }
        aead_sha256_ce_blocks(s, data, nblocks);
        for (i = 0u; i < 8u; i++) {
            aead_store_be32(st + 4u * i, s[i]);
        }
        aead_secure_zero(s, sizeof(s));
        return;
    }
    if (impl == AEAD_DIGEST_IMPL_ARMCE && d->family == AEAD_MD_FAM_SHA512) {
        uint64_t s[8];
        unsigned i;

        for (i = 0u; i < 8u; i++) {
            s[i] = aead_load_be64(st + 8u * i);
        }
        aead_sha512_ce_blocks(s, data, nblocks);
        for (i = 0u; i < 8u; i++) {
            aead_store_be64(st + 8u * i, s[i]);
        }
        aead_secure_zero(s, sizeof(s));
        return;
    }
#endif
    if (d->family == AEAD_MD_FAM_SHA512) {
        uint64_t s[8];
        unsigned i;

        for (i = 0u; i < 8u; i++) {
            s[i] = aead_load_be64(st + 8u * i);
        }
        aead_sha512_compress_bulk(s, data, nblocks);
        for (i = 0u; i < 8u; i++) {
            aead_store_be64(st + 8u * i, s[i]);
        }
        aead_secure_zero(s, sizeof(s));
    } else if (d->family == AEAD_MD_FAM_SHA256) {
        uint32_t s[8];
        unsigned i;

        for (i = 0u; i < 8u; i++) {
            s[i] = aead_load_be32(st + 4u * i);
        }
        aead_sha256_compress_bulk(s, data, nblocks);
        for (i = 0u; i < 8u; i++) {
            aead_store_be32(st + 4u * i, s[i]);
        }
        aead_secure_zero(s, sizeof(s));
    } else if (d->family == AEAD_MD_FAM_SM3) {
        uint32_t s[8];
        unsigned i;

        for (i = 0u; i < 8u; i++) {
            s[i] = aead_load_be32(st + 4u * i);
        }
        aead_sm3_compress_bulk(s, data, nblocks);
        for (i = 0u; i < 8u; i++) {
            aead_store_be32(st + 4u * i, s[i]);
        }
        aead_secure_zero(s, sizeof(s));
    } else if (d->family == AEAD_MD_FAM_SHA1) {
        uint32_t s[5];
        unsigned i;

        for (i = 0u; i < 5u; i++) {
            s[i] = aead_load_be32(st + 4u * i);
        }
        aead_sha1_compress_bulk(s, data, nblocks);
        for (i = 0u; i < 5u; i++) {
            aead_store_be32(st + 4u * i, s[i]);
        }
        aead_secure_zero(s, sizeof(s));
    } else {
        uint32_t s[4];
        unsigned i;

        for (i = 0u; i < 4u; i++) {
            s[i] = aead_load_le32(st + 4u * i);
        }
#if defined(AEAD_ARCH_X86_64)
        /*
         * MD5: the bulk path is the one that matters.  Hashing a large buffer
         * goes through here, not through aead_md5_compress_impl(), so wiring
         * only the single-block entry point would leave every large input on
         * the portable kernel.
         */
        if (impl == AEAD_DIGEST_IMPL_MD5_AVX2) {
            aead_md5_blocks_stream_avx2(s, data, nblocks);
        } else {
            aead_md5_compress_bulk(s, data, nblocks);
        }
#else
        (void)impl;
        aead_md5_compress_bulk(s, data, nblocks);
#endif
        for (i = 0u; i < 4u; i++) {
            aead_store_le32(st + 4u * i, s[i]);
        }
        aead_secure_zero(s, sizeof(s));
    }
}

static uint64_t aead_md_count_get(const aead_md_desc *d, const uint8_t *p)
{
    if (d->count_bytes == 16u) {
        return aead_load_be64(p + d->off_count + 8u);
    }
    return d->count_le != 0 ? aead_load_le64(p + d->off_count)
                            : aead_load_be64(p + d->off_count);
}

static void aead_md_count_set(const aead_md_desc *d, uint8_t *p, uint64_t v)
{
    if (d->count_bytes == 16u) {
        aead_store_be64(p + d->off_count, 0u);
        aead_store_be64(p + d->off_count + 8u, v);
    } else if (d->count_le != 0) {
        aead_store_le64(p + d->off_count, v);
    } else {
        aead_store_be64(p + d->off_count, v);
    }
}

static void aead_md_write_length(const aead_md_desc *d, uint8_t *p,
                                 uint64_t bits)
{
    if (d->count_bytes == 16u) {
        aead_store_be64(p, 0u);
        aead_store_be64(p + 8u, bits);
    } else if (d->count_le != 0) {
        aead_store_le64(p, bits);
    } else {
        aead_store_be64(p, bits);
    }
}

static aead_status aead_md_update(aead_digest_hdr *h, uint8_t *p,
                                  const aead_md_desc *d, const uint8_t *data,
                                  size_t len)
{
    uint64_t bits;
    size_t buffered;
    size_t off = 0u;

    if (data == NULL && len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    bits = aead_md_count_get(d, p);
    buffered = (size_t)((bits >> 3) % (uint64_t)d->block);

    if (buffered == 0u && len >= d->block) {
        size_t nblocks = len / d->block;

        aead_md_blocks(d, h->impl, p + d->off_state, data, nblocks);
        off = nblocks * d->block;
        bits += (uint64_t)off * 8u;
    }
    while (off < len) {
        size_t n = d->block - buffered;

        if (n > len - off) {
            n = len - off;
        }
        memcpy(p + d->off_buf + buffered, data + off, n);
        buffered += n;
        off += n;
        bits += (uint64_t)n * 8u;
        if (buffered == d->block) {
            d->compress(h->impl, p + d->off_state, p + d->off_buf);
            buffered = 0u;
        }
    }

    aead_md_count_set(d, p, bits);
    return AEAD_OK;
}

static void aead_md_final(aead_digest_hdr *h, uint8_t *p,
                          const aead_md_desc *d, uint8_t *out)
{
    uint64_t bits = aead_md_count_get(d, p);
    size_t buffered = (size_t)((bits >> 3) % (uint64_t)d->block);
    size_t len_bytes = (d->count_bytes == 16u) ? 16u : 8u;
    uint8_t *buf = p + d->off_buf;
    size_t i;

    buf[buffered] = 0x80u;
    buffered++;
    if (buffered > d->block - len_bytes) {
        while (buffered < d->block) {
            buf[buffered] = 0u;
            buffered++;
        }
        d->compress(h->impl, p + d->off_state, buf);
        buffered = 0u;
    }
    while (buffered < d->block - len_bytes) {
        buf[buffered] = 0u;
        buffered++;
    }
    aead_md_write_length(d, buf + d->block - len_bytes, bits);
    d->compress(h->impl, p + d->off_state, buf);

    if (d->state_le != 0) {
        for (i = 0u; i < d->out_bytes / 4u; i++) {
            aead_store_le32(out + 4u * i,
                            aead_load_le32(p + d->off_state + 4u * i));
        }
    } else if (d->block == 128u) {
        uint8_t full[64];

        for (i = 0u; i < 8u; i++) {
            aead_store_be64(full + 8u * i,
                            aead_load_be64(p + d->off_state + 8u * i));
        }
        memcpy(out, full, d->out_bytes);
        aead_secure_zero(full, sizeof(full));
    } else {
        for (i = 0u; i < d->out_bytes / 4u; i++) {
            aead_store_be32(out + 4u * i,
                            aead_load_be32(p + d->off_state + 4u * i));
        }
    }
}

/* ------------------------------------------------------------------ */
/* Initial values                                                      */
/* ------------------------------------------------------------------ */

static void aead_md5_init_payload(uint8_t *p)
{
    aead_store_le32(p + AEAD_MD5_OFF_STATE + 0u, 0x67452301u);
    aead_store_le32(p + AEAD_MD5_OFF_STATE + 4u, 0xefcdab89u);
    aead_store_le32(p + AEAD_MD5_OFF_STATE + 8u, 0x98badcfeu);
    aead_store_le32(p + AEAD_MD5_OFF_STATE + 12u, 0x10325476u);
}

static void aead_sha1_init_payload(uint8_t *p)
{
    aead_store_be32(p + AEAD_SHA1_OFF_STATE + 0u, 0x67452301u);
    aead_store_be32(p + AEAD_SHA1_OFF_STATE + 4u, 0xefcdab89u);
    aead_store_be32(p + AEAD_SHA1_OFF_STATE + 8u, 0x98badcfeu);
    aead_store_be32(p + AEAD_SHA1_OFF_STATE + 12u, 0x10325476u);
    aead_store_be32(p + AEAD_SHA1_OFF_STATE + 16u, 0xc3d2e1f0u);
}

static void aead_sha256_init_payload(uint8_t *p, aead_digest_alg alg)
{
    static const uint32_t iv256[8] = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
    };
    static const uint32_t iv224[8] = {
        0xc1059ed8u, 0x367cd507u, 0x3070dd17u, 0xf70e5939u,
        0xffc00b31u, 0x68581511u, 0x64f98fa7u, 0xbefa4fa4u
    };
    const uint32_t *iv = (alg == AEAD_DIGEST_SHA224) ? iv224 : iv256;
    unsigned i;

    for (i = 0u; i < 8u; i++) {
        aead_store_be32(p + AEAD_SHA256_OFF_STATE + 4u * i, iv[i]);
    }
}

static void aead_sm3_init_payload(uint8_t *p)
{
    static const uint32_t iv[8] = {
        0x7380166fu, 0x4914b2b9u, 0x172442d7u, 0xda8a0600u,
        0xa96f30bcu, 0x163138aau, 0xe38dee4du, 0xb0fb0e4eu
    };
    unsigned i;

    for (i = 0u; i < 8u; i++) {
        aead_store_be32(p + AEAD_SM3_OFF_STATE + 4u * i, iv[i]);
    }
}

static void aead_sha512_init_payload(uint8_t *p, aead_digest_alg alg)
{
    static const uint64_t iv512[8] = {
        0x6a09e667f3bcc908ull, 0xbb67ae8584caa73bull,
        0x3c6ef372fe94f82bull, 0xa54ff53a5f1d36f1ull,
        0x510e527fade682d1ull, 0x9b05688c2b3e6c1full,
        0x1f83d9abfb41bd6bull, 0x5be0cd19137e2179ull
    };
    static const uint64_t iv384[8] = {
        0xcbbb9d5dc1059ed8ull, 0x629a292a367cd507ull,
        0x9159015a3070dd17ull, 0x152fecd8f70e5939ull,
        0x67332667ffc00b31ull, 0x8eb44a8768581511ull,
        0xdb0c2e0d64f98fa7ull, 0x47b5481dbefa4fa4ull
    };
    static const uint64_t iv512_224[8] = {
        0x8c3d37c819544da2ull, 0x73e1996689dcd4d6ull,
        0x1dfab7ae32ff9c82ull, 0x679dd514582f9fcfull,
        0x0f6d2b697bd44da8ull, 0x77e36f7304c48942ull,
        0x3f9d85a86a1d36c8ull, 0x1112e6ad91d692a1ull
    };
    static const uint64_t iv512_256[8] = {
        0x22312194fc2bf72cull, 0x9f555fa3c84c64c2ull,
        0x2393b86b6f53b151ull, 0x963877195940eabdull,
        0x96283ee2a88effe3ull, 0xbe5e1e2553863992ull,
        0x2b0199fc2c85b8aaull, 0x0eb72ddc81c52ca2ull
    };
    const uint64_t *iv;
    unsigned i;

    switch (alg) {
    case AEAD_DIGEST_SHA384:     iv = iv384;      break;
    case AEAD_DIGEST_SHA512_224: iv = iv512_224;  break;
    case AEAD_DIGEST_SHA512_256: iv = iv512_256;  break;
    default:                     iv = iv512;      break;
    }
    for (i = 0u; i < 8u; i++) {
        aead_store_be64(p + AEAD_SHA512_OFF_STATE + 8u * i, iv[i]);
    }
}

/* ------------------------------------------------------------------ */
/* Keccak sponge                                                       */
/* ------------------------------------------------------------------ */

static uint64_t aead_keccak_state_get(const uint8_t *p, unsigned i)
{
    return aead_load_le64(p + AEAD_KECCAK_OFF_STATE + 8u * i);
}

static void aead_keccak_state_set(uint8_t *p, unsigned i, uint64_t v)
{
    aead_store_le64(p + AEAD_KECCAK_OFF_STATE + 8u * i, v);
}

static void aead_keccak_permute_st(uint64_t st[25], unsigned impl)
{
#if defined(AEAD_ARCH_X86_64)
    if (impl == AEAD_DIGEST_IMPL_AVX512) {
        aead_sha3_avx512_f1600(st);
    } else if (impl == AEAD_DIGEST_IMPL_BMI) {
        aead_sha3_bmi_f1600(st);
    } else {
        aead_keccak_f1600(st);
    }
#else
    (void)impl;
    aead_keccak_f1600(st);
#endif
}

static void aead_keccak_permute(uint8_t *p, unsigned impl)
{
    uint64_t st[25];
    unsigned i;

    for (i = 0u; i < 25u; i++) {
        st[i] = aead_keccak_state_get(p, i);
    }
    aead_keccak_permute_st(st, impl);
    for (i = 0u; i < 25u; i++) {
        aead_keccak_state_set(p, i, st[i]);
    }
    aead_secure_zero(st, sizeof(st));
}

static size_t aead_keccak_pos_get(const uint8_t *p)
{
    return (size_t)aead_load_le64(p + AEAD_KECCAK_OFF_POS);
}

static void aead_keccak_pos_set(uint8_t *p, size_t pos)
{
    aead_store_le64(p + AEAD_KECCAK_OFF_POS, (uint64_t)pos);
}

static aead_status aead_keccak_update(aead_digest_hdr *h, uint8_t *p,
                                      const uint8_t *data, size_t len)
{
    uint64_t st[25];
    size_t rate = aead_digest_block_bytes((aead_digest_alg)h->alg);
    size_t pos = aead_keccak_pos_get(p);
    unsigned i;

    if (data == NULL && len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    for (i = 0u; i < 25u; i++) {
        st[i] = aead_keccak_state_get(p, i);
    }

    while (len != 0u) {
        if ((pos & 7u) == 0u && len >= 8u && pos + 8u <= rate) {
            st[pos >> 3] ^= aead_load_le64(data);
            pos += 8u;
            data += 8u;
            len -= 8u;
        } else {
            size_t n = rate - pos;
            size_t k;

            if (n > len) {
                n = len;
            }
            for (k = 0u; k < n; k++) {
                st[(pos + k) >> 3] ^=
                    (uint64_t)data[k] << (8u * (unsigned)((pos + k) & 7u));
            }
            pos += n;
            data += n;
            len -= n;
        }
        if (pos == rate) {
            /* Permute in place: the context copy is only needed when the
             * caller's next call may observe it, which is never the case
             * inside this loop. */
            aead_keccak_permute_st(st, h->impl);
            pos = 0u;
        }
    }

    for (i = 0u; i < 25u; i++) {
        aead_keccak_state_set(p, i, st[i]);
    }
    aead_keccak_pos_set(p, pos);
    aead_secure_zero(st, sizeof(st));
    return AEAD_OK;
}

static void aead_keccak_pad(aead_digest_hdr *h, uint8_t *p, uint8_t domain)
{
    uint64_t st[25];
    size_t rate = aead_digest_block_bytes((aead_digest_alg)h->alg);
    size_t pos = aead_keccak_pos_get(p);
    unsigned i;

    for (i = 0u; i < 25u; i++) {
        st[i] = aead_keccak_state_get(p, i);
    }
    st[pos >> 3] ^= (uint64_t)domain << (8u * (unsigned)(pos & 7u));
    st[(rate - 1u) >> 3] ^=
        (uint64_t)0x80u << (8u * (unsigned)((rate - 1u) & 7u));
    for (i = 0u; i < 25u; i++) {
        aead_keccak_state_set(p, i, st[i]);
    }
    aead_keccak_permute(p, h->impl);
    aead_keccak_pos_set(p, 0u);
    aead_secure_zero(st, sizeof(st));
}

static void aead_keccak_extract(const uint8_t *p, size_t pos, uint8_t *out,
                                size_t len)
{
    size_t k;

    for (k = 0u; k < len; k++) {
        uint64_t lane = aead_keccak_state_get(p, (unsigned)((pos + k) >> 3));
        out[k] = (uint8_t)(lane >> (8u * (unsigned)((pos + k) & 7u)));
    }
}

static void aead_keccak_squeeze(aead_digest_hdr *h, uint8_t *p, uint8_t *out,
                                size_t len)
{
    size_t rate = aead_digest_block_bytes((aead_digest_alg)h->alg);
    size_t pos = aead_keccak_pos_get(p);

    while (len != 0u) {
        size_t n = rate - pos;

        if (n > len) {
            n = len;
        }
        aead_keccak_extract(p, pos, out, n);
        out += n;
        len -= n;
        pos += n;
        if (pos == rate && len != 0u) {
            aead_keccak_permute(p, h->impl);
            pos = 0u;
        }
    }
    aead_keccak_pos_set(p, pos);
}

/* ------------------------------------------------------------------ */
/* BLAKE2                                                              */
/* ------------------------------------------------------------------ */

static uint64_t aead_blake2_buflen_get(const uint8_t *p)
{
    return aead_load_le64(p + AEAD_BLAKE2_OFF_BUFLEN);
}

static void aead_blake2_buflen_set(uint8_t *p, uint64_t v)
{
    aead_store_le64(p + AEAD_BLAKE2_OFF_BUFLEN, v);
}

static void aead_blake2_init_payload(uint8_t *p, aead_digest_alg alg)
{
    static const uint64_t ivb[8] = {
        0x6a09e667f3bcc908ull, 0xbb67ae8584caa73bull,
        0x3c6ef372fe94f82bull, 0xa54ff53a5f1d36f1ull,
        0x510e527fade682d1ull, 0x9b05688c2b3e6c1full,
        0x1f83d9abfb41bd6bull, 0x5be0cd19137e2179ull
    };
    static const uint32_t ivs[8] = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
    };
    size_t outlen = aead_digest_out_bytes(alg);
    unsigned i;

    if (alg == AEAD_DIGEST_BLAKE2B) {
        for (i = 0u; i < 8u; i++) {
            aead_store_le64(p + AEAD_BLAKE2_OFF_H + 8u * i, ivb[i]);
        }
        aead_store_le64(p + AEAD_BLAKE2_OFF_H,
                        ivb[0] ^ (0x01010000ull ^ (uint64_t)outlen));
    } else {
        for (i = 0u; i < 8u; i++) {
            aead_store_le32(p + AEAD_BLAKE2_OFF_H + 4u * i, ivs[i]);
        }
        aead_store_le32(p + AEAD_BLAKE2_OFF_H,
                        ivs[0] ^ (0x01010000u ^ (uint32_t)outlen));
    }
    aead_store_le64(p + AEAD_BLAKE2_OFF_BUFLEN, 0u);
    aead_store_le64(p + AEAD_BLAKE2_OFF_OUTLEN, (uint64_t)outlen);
    aead_store_le64(p + AEAD_BLAKE2_OFF_T, 0u);
    aead_store_le64(p + AEAD_BLAKE2_OFF_T + 8u, 0u);
}

static void aead_blake2b_t_add(uint8_t *p, uint64_t n)
{
    uint64_t lo = aead_load_le64(p + AEAD_BLAKE2_OFF_T);
    uint64_t hi = aead_load_le64(p + AEAD_BLAKE2_OFF_T + 8u);

    lo += n;
    if (lo < n) {
        hi++;
    }
    aead_store_le64(p + AEAD_BLAKE2_OFF_T, lo);
    aead_store_le64(p + AEAD_BLAKE2_OFF_T + 8u, hi);
}

static void aead_blake2s_t_add(uint8_t *p, uint32_t n)
{
    uint32_t lo = aead_load_le32(p + AEAD_BLAKE2_OFF_T);
    uint32_t hi = aead_load_le32(p + AEAD_BLAKE2_OFF_T + 4u);

    lo += n;
    if (lo < n) {
        hi++;
    }
    aead_store_le32(p + AEAD_BLAKE2_OFF_T, lo);
    aead_store_le32(p + AEAD_BLAKE2_OFF_T + 4u, hi);
}

/* Compress a run of complete, non-final BLAKE2s blocks.  Mirrors
 * aead_blake2b_blocks_ctx: the counter for the first block is the current total
 * plus one block, and the caller leaves at least one byte buffered for
 * finalisation, so no block in this run is final.
 *
 * Before this existed, BLAKE2s fell into the per-block loop below, which
 * reloads the chaining value from the context and calls aead_blake2_compress()
 * for every 64-byte block.  BLAKE2b had the bulk path and BLAKE2s did not, which
 * is one of the two reasons BLAKE2s measured 0.63x against OpenSSL while
 * BLAKE2b measured 1.08-1.11x. */
static void aead_blake2s_blocks_ctx(uint8_t *p, const uint8_t *data,
                                    size_t nblocks)
{
    uint32_t h[8];
    uint32_t t0 = aead_load_le32(p + AEAD_BLAKE2_OFF_T);
    uint32_t t1 = aead_load_le32(p + AEAD_BLAKE2_OFF_T + 4u);
    uint32_t span = (uint32_t)(nblocks * 64u);
    uint32_t new_t0 = t0 + span;
    uint32_t new_t1 = t1 + (uint32_t)(new_t0 < span);
    uint32_t first_t0 = t0 + 64u;
    uint32_t first_t1 = t1 + (uint32_t)(first_t0 < 64u);
    unsigned i;

    for (i = 0u; i < 8u; i++) {
        h[i] = aead_load_le32(p + AEAD_BLAKE2_OFF_H + 4u * i);
    }
    aead_blake2s_compress_bulk(h, data, nblocks, first_t0, first_t1);
    for (i = 0u; i < 8u; i++) {
        aead_store_le32(p + AEAD_BLAKE2_OFF_H + 4u * i, h[i]);
    }
    aead_store_le32(p + AEAD_BLAKE2_OFF_T, new_t0);
    aead_store_le32(p + AEAD_BLAKE2_OFF_T + 4u, new_t1);
    aead_secure_zero(h, sizeof(h));
}

/* Compress a run of complete, non-final BLAKE2b blocks.  The counter for the
 * first block is the current total plus one block; the caller leaves at least
 * one byte buffered for finalisation, so no block in this run is final. */
static void aead_blake2b_blocks_ctx(uint8_t *p, const uint8_t *data,
                                    size_t nblocks)
{
    uint64_t h[8];
    uint64_t t0 = aead_load_le64(p + AEAD_BLAKE2_OFF_T);
    uint64_t t1 = aead_load_le64(p + AEAD_BLAKE2_OFF_T + 8u);
    uint64_t span = (uint64_t)nblocks * 128u;
    uint64_t new_t0 = t0 + span;
    uint64_t new_t1 = t1 + (uint64_t)(new_t0 < span);
    uint64_t first_t0 = t0 + 128u;
    uint64_t first_t1 = t1 + (uint64_t)(first_t0 < 128u);
    unsigned i;

    for (i = 0u; i < 8u; i++) {
        h[i] = aead_load_le64(p + AEAD_BLAKE2_OFF_H + 8u * i);
    }
    aead_blake2b_compress_bulk(h, data, nblocks, first_t0, first_t1);
    for (i = 0u; i < 8u; i++) {
        aead_store_le64(p + AEAD_BLAKE2_OFF_H + 8u * i, h[i]);
    }
    aead_store_le64(p + AEAD_BLAKE2_OFF_T, new_t0);
    aead_store_le64(p + AEAD_BLAKE2_OFF_T + 8u, new_t1);
    aead_secure_zero(h, sizeof(h));
}

static void aead_blake2_compress(uint8_t *p, const uint8_t *block, int last,
                                 int is_blake2b)
{
    if (is_blake2b != 0) {
        uint64_t h[8];
        unsigned i;

        for (i = 0u; i < 8u; i++) {
            h[i] = aead_load_le64(p + AEAD_BLAKE2_OFF_H + 8u * i);
        }
        aead_blake2b_compress(h, block,
                              aead_load_le64(p + AEAD_BLAKE2_OFF_T),
                              aead_load_le64(p + AEAD_BLAKE2_OFF_T + 8u),
                              last);
        for (i = 0u; i < 8u; i++) {
            aead_store_le64(p + AEAD_BLAKE2_OFF_H + 8u * i, h[i]);
        }
        aead_secure_zero(h, sizeof(h));
    } else {
        uint32_t h[8];
        unsigned i;

        for (i = 0u; i < 8u; i++) {
            h[i] = aead_load_le32(p + AEAD_BLAKE2_OFF_H + 4u * i);
        }
        aead_blake2s_compress(h, block,
                              aead_load_le32(p + AEAD_BLAKE2_OFF_T),
                              aead_load_le32(p + AEAD_BLAKE2_OFF_T + 4u),
                              last);
        for (i = 0u; i < 8u; i++) {
            aead_store_le32(p + AEAD_BLAKE2_OFF_H + 4u * i, h[i]);
        }
        aead_secure_zero(h, sizeof(h));
    }
}

static aead_status aead_blake2_update(uint8_t *p, const uint8_t *data,
                                      size_t len, int is_blake2b)
{
    size_t block = (is_blake2b != 0) ? 128u : 64u;
    size_t buflen = (size_t)aead_blake2_buflen_get(p);
    uint8_t *buf = p + AEAD_BLAKE2_OFF_BUF;

    if (data == NULL && len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (len != 0u) {
        size_t fill = block - buflen;

        if (len > fill) {
            memcpy(buf + buflen, data, fill);
            if (is_blake2b != 0) {
                aead_blake2b_t_add(p, (uint64_t)block);
            } else {
                aead_blake2s_t_add(p, (uint32_t)block);
            }
            aead_blake2_compress(p, buf, 0, is_blake2b);
            data += fill;
            len -= fill;
            buflen = 0u;
            if (len > block) {
                size_t nblocks = (len - 1u) / block;

                if (is_blake2b != 0) {
                    aead_blake2b_blocks_ctx(p, data, nblocks);
                } else {
                    aead_blake2s_blocks_ctx(p, data, nblocks);
                }
                data += nblocks * block;
                len -= nblocks * block;
            } else {
                while (len > block) {
                    if (is_blake2b != 0) {
                        aead_blake2b_t_add(p, (uint64_t)block);
                    } else {
                        aead_blake2s_t_add(p, (uint32_t)block);
                    }
                    aead_blake2_compress(p, data, 0, is_blake2b);
                    data += block;
                    len -= block;
                }
            }
        }
        memcpy(buf + buflen, data, len);
        buflen += len;
    }

    aead_blake2_buflen_set(p, (uint64_t)buflen);
    return AEAD_OK;
}

static void aead_blake2_final(uint8_t *p, uint8_t *out, int is_blake2b)
{
    size_t block = (is_blake2b != 0) ? 128u : 64u;
    size_t buflen = (size_t)aead_blake2_buflen_get(p);
    size_t outlen = (size_t)aead_load_le64(p + AEAD_BLAKE2_OFF_OUTLEN);
    uint8_t *buf = p + AEAD_BLAKE2_OFF_BUF;
    size_t i;

    if (is_blake2b != 0) {
        aead_blake2b_t_add(p, (uint64_t)buflen);
    } else {
        aead_blake2s_t_add(p, (uint32_t)buflen);
    }
    for (i = buflen; i < block; i++) {
        buf[i] = 0u;
    }
    aead_blake2_compress(p, buf, 1, is_blake2b);
    aead_blake2_buflen_set(p, 0u);

    if (is_blake2b != 0) {
        for (i = 0u; i < outlen / 8u; i++) {
            aead_store_le64(out + 8u * i,
                            aead_load_le64(p + AEAD_BLAKE2_OFF_H + 8u * i));
        }
    } else {
        for (i = 0u; i < outlen / 4u; i++) {
            aead_store_le32(out + 4u * i,
                            aead_load_le32(p + AEAD_BLAKE2_OFF_H + 4u * i));
        }
    }
}

/* ------------------------------------------------------------------ */
/* Public streaming API                                                */
/* ------------------------------------------------------------------ */

static aead_status aead_digest_init_at(uint8_t *p, aead_digest_alg alg,
                                       unsigned impl)
{
    aead_digest_hdr *h = aead_digest_hdr_of(p);

    /* Only the bytes this algorithm can use are cleared: a 512-byte memset on
     * every init() is measurable for short one-shot messages. */
    memset(p, 0, aead_digest_used_bytes(alg));
    h->magic = AEAD_DIGEST_MAGIC;
    h->alg = (uint8_t)alg;
    h->kind = aead_digest_tab[alg].is_xof != 0u ? 2u : 1u;
    h->state = (uint8_t)AEAD_DIGEST_STATE_ABSORB;
    h->impl = (uint8_t)impl;

    switch (alg) {
    case AEAD_DIGEST_MD5:
        aead_md5_init_payload(p);
        break;
    case AEAD_DIGEST_SHA1:
        aead_sha1_init_payload(p);
        break;
    case AEAD_DIGEST_SHA224:
    case AEAD_DIGEST_SHA256:
        aead_sha256_init_payload(p, alg);
        break;
    case AEAD_DIGEST_SHA384:
    case AEAD_DIGEST_SHA512:
    case AEAD_DIGEST_SHA512_224:
    case AEAD_DIGEST_SHA512_256:
        aead_sha512_init_payload(p, alg);
        break;
    case AEAD_DIGEST_SHA3_224:
    case AEAD_DIGEST_SHA3_256:
    case AEAD_DIGEST_SHA3_384:
    case AEAD_DIGEST_SHA3_512:
    case AEAD_DIGEST_SHAKE128:
    case AEAD_DIGEST_SHAKE256:
        aead_keccak_pos_set(p, 0u);
        break;
    case AEAD_DIGEST_BLAKE2B:
    case AEAD_DIGEST_BLAKE2S:
        aead_blake2_init_payload(p, alg);
        break;
    case AEAD_DIGEST_SM3:
        aead_sm3_init_payload(p);
        break;
    case AEAD_DIGEST_ASCON_HASH256:
        aead_ascon_hash_init_payload(p);
        break;
    default:
        return AEAD_ERR_INVALID_ARG;
    }
    return AEAD_OK;
}

aead_status aead_digest_init(aead_digest_ctx *ctx, aead_digest_alg alg)
{
    unsigned impl;

    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_digest_alg_valid(alg)) {
        return AEAD_ERR_INVALID_ARG;
    }
    impl = aead_digest_pick_impl(alg);
    return aead_digest_init_at(ctx->opaque, alg, impl);
}

aead_status aead_xof_init(aead_digest_ctx *ctx, aead_digest_alg alg)
{
    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_digest_alg_valid(alg)) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (aead_digest_tab[alg].is_xof == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    return aead_digest_init_at(ctx->opaque, alg, aead_digest_pick_impl(alg));
}

static aead_status aead_digest_update_at(aead_digest_hdr *h, uint8_t *p,
                                         const uint8_t *data, size_t len)
{
    aead_digest_alg alg;

    if (!aead_digest_hdr_valid(p)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (h->state != (uint8_t)AEAD_DIGEST_STATE_ABSORB) {
        return AEAD_ERR_STATE;
    }
    if (data == NULL && len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    alg = (aead_digest_alg)h->alg;

    switch (alg) {
    case AEAD_DIGEST_MD5: {
        static const aead_md_desc d = {
            64u, 16u, AEAD_MD5_OFF_STATE, AEAD_MD5_OFF_COUNT,
            AEAD_MD5_OFF_BUF, 8u, 1, 1, AEAD_MD_FAM_MD5,
            aead_md5_compress_impl
        };
        return aead_md_update(h, p, &d, data, len);
    }
    case AEAD_DIGEST_SHA1: {
        static const aead_md_desc d = {
            64u, 20u, AEAD_SHA1_OFF_STATE, AEAD_SHA1_OFF_COUNT,
            AEAD_SHA1_OFF_BUF, 8u, 0, 0, AEAD_MD_FAM_SHA1,
            aead_sha1_compress_impl
        };
        return aead_md_update(h, p, &d, data, len);
    }
    case AEAD_DIGEST_SHA224:
    case AEAD_DIGEST_SHA256: {
        static const aead_md_desc d = {
            64u, 32u, AEAD_SHA256_OFF_STATE, AEAD_SHA256_OFF_COUNT,
            AEAD_SHA256_OFF_BUF, 8u, 0, 0, AEAD_MD_FAM_SHA256,
            aead_sha256_compress_impl
        };
        return aead_md_update(h, p, &d, data, len);
    }
    case AEAD_DIGEST_SHA384:
    case AEAD_DIGEST_SHA512:
    case AEAD_DIGEST_SHA512_224:
    case AEAD_DIGEST_SHA512_256: {
        static const aead_md_desc d = {
            128u, 64u, AEAD_SHA512_OFF_STATE, AEAD_SHA512_OFF_COUNT,
            AEAD_SHA512_OFF_BUF, 16u, 0, 0, AEAD_MD_FAM_SHA512,
            aead_sha512_compress_impl
        };
        return aead_md_update(h, p, &d, data, len);
    }
    case AEAD_DIGEST_SHA3_224:
    case AEAD_DIGEST_SHA3_256:
    case AEAD_DIGEST_SHA3_384:
    case AEAD_DIGEST_SHA3_512:
    case AEAD_DIGEST_SHAKE128:
    case AEAD_DIGEST_SHAKE256:
        return aead_keccak_update(h, p, data, len);
    case AEAD_DIGEST_BLAKE2B:
        return aead_blake2_update(p, data, len, 1);
    case AEAD_DIGEST_BLAKE2S:
        return aead_blake2_update(p, data, len, 0);
    case AEAD_DIGEST_SM3: {
        static const aead_md_desc d = {
            64u, 32u, AEAD_SM3_OFF_STATE, AEAD_SM3_OFF_COUNT,
            AEAD_SM3_OFF_BUF, 8u, 0, 0, AEAD_MD_FAM_SM3,
            aead_sm3_compress_impl
        };
        return aead_md_update(h, p, &d, data, len);
    }
    case AEAD_DIGEST_ASCON_HASH256:
        return aead_ascon_hash_update(h, p, data, len);
    default:
        return AEAD_ERR_CTX_CORRUPT;
    }
}

static void aead_digest_fixed_output(aead_digest_hdr *h, uint8_t *p,
                                     uint8_t *out)
{
    aead_digest_alg alg = (aead_digest_alg)h->alg;

    switch (alg) {
    case AEAD_DIGEST_MD5: {
        static const aead_md_desc d = {
            64u, 16u, AEAD_MD5_OFF_STATE, AEAD_MD5_OFF_COUNT,
            AEAD_MD5_OFF_BUF, 8u, 1, 1, AEAD_MD_FAM_MD5,
            aead_md5_compress_impl
        };
        aead_md_final(h, p, &d, out);
        break;
    }
    case AEAD_DIGEST_SHA1: {
        static const aead_md_desc d = {
            64u, 20u, AEAD_SHA1_OFF_STATE, AEAD_SHA1_OFF_COUNT,
            AEAD_SHA1_OFF_BUF, 8u, 0, 0, AEAD_MD_FAM_SHA1,
            aead_sha1_compress_impl
        };
        aead_md_final(h, p, &d, out);
        break;
    }
    case AEAD_DIGEST_SHA224:
    case AEAD_DIGEST_SHA256: {
        aead_md_desc d = {
            64u, aead_digest_out_bytes(alg), AEAD_SHA256_OFF_STATE,
            AEAD_SHA256_OFF_COUNT, AEAD_SHA256_OFF_BUF, 8u, 0, 0,
            AEAD_MD_FAM_SHA256, aead_sha256_compress_impl
        };
        aead_md_final(h, p, &d, out);
        break;
    }
    case AEAD_DIGEST_SHA384:
    case AEAD_DIGEST_SHA512:
    case AEAD_DIGEST_SHA512_224:
    case AEAD_DIGEST_SHA512_256: {
        aead_md_desc d = {
            128u, aead_digest_out_bytes(alg), AEAD_SHA512_OFF_STATE,
            AEAD_SHA512_OFF_COUNT, AEAD_SHA512_OFF_BUF, 16u, 0, 0,
            AEAD_MD_FAM_SHA512, aead_sha512_compress_impl
        };
        aead_md_final(h, p, &d, out);
        break;
    }
    case AEAD_DIGEST_SHA3_224:
    case AEAD_DIGEST_SHA3_256:
    case AEAD_DIGEST_SHA3_384:
    case AEAD_DIGEST_SHA3_512:
        aead_keccak_pad(h, p, 0x06u);
        aead_keccak_extract(p, 0u, out, aead_digest_out_bytes(alg));
        aead_keccak_pos_set(p, aead_digest_out_bytes(alg));
        break;
    case AEAD_DIGEST_BLAKE2B:
        aead_blake2_final(p, out, 1);
        break;
    case AEAD_DIGEST_BLAKE2S:
        aead_blake2_final(p, out, 0);
        break;
    case AEAD_DIGEST_SM3: {
        static const aead_md_desc d = {
            64u, 32u, AEAD_SM3_OFF_STATE, AEAD_SM3_OFF_COUNT,
            AEAD_SM3_OFF_BUF, 8u, 0, 0, AEAD_MD_FAM_SM3,
            aead_sm3_compress_impl
        };
        aead_md_final(h, p, &d, out);
        break;
    }
    case AEAD_DIGEST_ASCON_HASH256:
        aead_ascon_hash_final(h, p, out);
        break;
    default:
        break;
    }
}

aead_status aead_digest_update(aead_digest_ctx *ctx, const uint8_t *data,
                               size_t len)
{
    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    return aead_digest_update_at(aead_digest_hdr_of(ctx->opaque), ctx->opaque,
                                 data, len);
}

aead_status aead_xof_update(aead_digest_ctx *ctx, const uint8_t *data,
                            size_t len)
{
    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_digest_hdr_valid(ctx->opaque)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (aead_digest_hdr_of(ctx->opaque)->kind != 2u) {
        return AEAD_ERR_INVALID_ARG;
    }
    return aead_digest_update_at(aead_digest_hdr_of(ctx->opaque), ctx->opaque,
                                 data, len);
}

aead_status aead_digest_final(aead_digest_ctx *ctx, uint8_t *out,
                              size_t out_cap, size_t *out_len)
{
    aead_digest_hdr *h;
    size_t need;

    if (ctx == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_digest_hdr_valid(ctx->opaque)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    h = aead_digest_hdr_of(ctx->opaque);
    if (h->state != (uint8_t)AEAD_DIGEST_STATE_ABSORB) {
        return AEAD_ERR_STATE;
    }
    if (h->kind != 1u) {
        return AEAD_ERR_INVALID_ARG;   /* XOF: use aead_xof_squeeze() */
    }
    need = aead_digest_out_bytes((aead_digest_alg)h->alg);
    if (out_cap < need) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    aead_digest_fixed_output(h, ctx->opaque, out);
    h->state = (uint8_t)AEAD_DIGEST_STATE_FINAL;
    if (out_len != NULL) {
        *out_len = need;
    }
    return AEAD_OK;
}

aead_status aead_xof_squeeze(aead_digest_ctx *ctx, uint8_t *out, size_t len)
{
    aead_digest_hdr *h;

    if (ctx == NULL || (out == NULL && len != 0u)) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_digest_hdr_valid(ctx->opaque)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    h = aead_digest_hdr_of(ctx->opaque);
    if (h->kind != 2u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (h->state == (uint8_t)AEAD_DIGEST_STATE_ABSORB) {
        aead_keccak_pad(h, ctx->opaque, 0x1fu);
        h->state = (uint8_t)AEAD_DIGEST_STATE_FINAL;
    } else if (h->state != (uint8_t)AEAD_DIGEST_STATE_FINAL) {
        return AEAD_ERR_STATE;
    }
    aead_keccak_squeeze(h, ctx->opaque, out, len);
    return AEAD_OK;
}

void aead_digest_clear(aead_digest_ctx *ctx)
{
    if (ctx != NULL) {
        aead_digest_wipe(ctx->opaque, (size_t)AEAD_DIGEST_CTX_BYTES);
    }
}

aead_status aead_digest(aead_digest_alg alg, const uint8_t *data, size_t len,
                        uint8_t *out, size_t out_cap, size_t *out_len)
{
    aead_digest_ctx ctx;
    aead_status st;

    if (out == NULL || (data == NULL && len != 0u)) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_digest_alg_valid(alg)) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (aead_digest_tab[alg].is_xof != 0u) {
        st = aead_xof_init(&ctx, alg);
        if (st != AEAD_OK) {
            return st;
        }
        st = aead_xof_update(&ctx, data, len);
        if (st == AEAD_OK) {
            st = aead_xof_squeeze(&ctx, out, out_cap);
        }
        if (st == AEAD_OK && out_len != NULL) {
            *out_len = out_cap;
        }
        aead_digest_wipe(ctx.opaque, aead_digest_used_bytes(alg));
        return st;
    }
    if (out_cap < aead_digest_out_bytes(alg)) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    st = aead_digest_init(&ctx, alg);
    if (st != AEAD_OK) {
        return st;
    }
    st = aead_digest_update(&ctx, data, len);
    if (st == AEAD_OK) {
        st = aead_digest_final(&ctx, out, out_cap, out_len);
    }
    aead_digest_wipe(ctx.opaque, aead_digest_used_bytes(alg));
    return st;
}

/* ------------------------------------------------------------------ */
/* One-shot convenience wrappers                                       */
/* ------------------------------------------------------------------ */

static aead_status aead_digest_fixed_oneshot(aead_digest_alg alg,
                                             const uint8_t *d, size_t n,
                                             uint8_t *out)
{
    size_t out_len = 0u;

    return aead_digest(alg, d, n, out, aead_digest_out_bytes(alg), &out_len);
}

aead_status aead_md5(const uint8_t *d, size_t n, uint8_t out[16])
{
    return aead_digest_fixed_oneshot(AEAD_DIGEST_MD5, d, n, out);
}

aead_status aead_sha1(const uint8_t *d, size_t n, uint8_t out[20])
{
    return aead_digest_fixed_oneshot(AEAD_DIGEST_SHA1, d, n, out);
}

aead_status aead_sha224(const uint8_t *d, size_t n, uint8_t out[28])
{
    return aead_digest_fixed_oneshot(AEAD_DIGEST_SHA224, d, n, out);
}

aead_status aead_sha384(const uint8_t *d, size_t n, uint8_t out[48])
{
    return aead_digest_fixed_oneshot(AEAD_DIGEST_SHA384, d, n, out);
}

aead_status aead_sha512(const uint8_t *d, size_t n, uint8_t out[64])
{
    return aead_digest_fixed_oneshot(AEAD_DIGEST_SHA512, d, n, out);
}

aead_status aead_sha512_224(const uint8_t *d, size_t n, uint8_t out[28])
{
    return aead_digest_fixed_oneshot(AEAD_DIGEST_SHA512_224, d, n, out);
}

aead_status aead_sha512_256(const uint8_t *d, size_t n, uint8_t out[32])
{
    return aead_digest_fixed_oneshot(AEAD_DIGEST_SHA512_256, d, n, out);
}

aead_status aead_sha3_224(const uint8_t *d, size_t n, uint8_t out[28])
{
    return aead_digest_fixed_oneshot(AEAD_DIGEST_SHA3_224, d, n, out);
}

aead_status aead_sha3_256(const uint8_t *d, size_t n, uint8_t out[32])
{
    return aead_digest_fixed_oneshot(AEAD_DIGEST_SHA3_256, d, n, out);
}

aead_status aead_sha3_384(const uint8_t *d, size_t n, uint8_t out[48])
{
    return aead_digest_fixed_oneshot(AEAD_DIGEST_SHA3_384, d, n, out);
}

aead_status aead_sha3_512(const uint8_t *d, size_t n, uint8_t out[64])
{
    return aead_digest_fixed_oneshot(AEAD_DIGEST_SHA3_512, d, n, out);
}

aead_status aead_shake128(const uint8_t *d, size_t n, uint8_t *out,
                          size_t out_len)
{
    return aead_digest(AEAD_DIGEST_SHAKE128, d, n, out, out_len, NULL);
}

aead_status aead_shake256(const uint8_t *d, size_t n, uint8_t *out,
                          size_t out_len)
{
    return aead_digest(AEAD_DIGEST_SHAKE256, d, n, out, out_len, NULL);
}

aead_status aead_blake2b(const uint8_t *d, size_t n, uint8_t out[64])
{
    return aead_digest_fixed_oneshot(AEAD_DIGEST_BLAKE2B, d, n, out);
}

aead_status aead_blake2s(const uint8_t *d, size_t n, uint8_t out[32])
{
    return aead_digest_fixed_oneshot(AEAD_DIGEST_BLAKE2S, d, n, out);
}

aead_status aead_sm3(const uint8_t *d, size_t n, uint8_t out[32])
{
    return aead_digest_fixed_oneshot(AEAD_DIGEST_SM3, d, n, out);
}

aead_status aead_ascon_hash256(const uint8_t *d, size_t n, uint8_t out[32])
{
    return aead_digest_fixed_oneshot(AEAD_DIGEST_ASCON_HASH256, d, n, out);
}
