/*
 * aead.h -- merged contract: umbrella header, algorithm registry, C++ wrapper.
 *
 * Including this header pulls in every public declaration of the frozen 1.x
 * core (AES/SM4/ChaCha20/Poly1305/modes/AEAD/KDF/version/cpu/common) plus the
 * C++ RAII contract.  The additive headers -- aead_digest.h, aead_pq.h and
 * aead_pq_sig.h -- are deliberately NOT pulled in here: they extend the 1.x
 * core without changing it, so a translation unit that needs one includes the
 * narrow additive header directly.  A translation unit that needs one
 * algorithm may likewise include the narrow header instead; all narrow
 * headers are self-contained.
 *
 * INCLUDE GRAPH (acyclic; aead_common.h has no dependencies):
 *
 *   aead.h
 *    +-- aead_common.h          (no dependencies)
 *    +-- aead_version.h    -> aead_common.h
 *    +-- aead_cpu.h        -> aead_common.h
 *    +-- aead_aes.h        -> aead_common.h
 *    +-- aead_sm4.h        -> aead_common.h
 *    +-- aead_chacha20.h   -> aead_common.h
 *    +-- aead_poly1305.h   -> aead_common.h
 *    +-- aead_modes.h      -> aead_common.h
 *    +-- aead_aead.h       -> aead_common.h, aead_cpu.h, aead_modes.h
 *    +-- aead_kdf.h        -> aead_common.h
 *
 *   aead.hpp (C++ facade) additionally includes aead_digest.h, aead_pq.h and
 *   aead_pq_sig.h so that C++ callers get the full API in one include.
 */

#ifndef AEAD_H_INCLUDED
#define AEAD_H_INCLUDED

#include "aead_common.h"
#include "aead_version.h"
#include "aead_cpu.h"
#include "aead_aes.h"
#include "aead_sm4.h"
#include "aead_chacha20.h"
#include "aead_poly1305.h"
#include "aead_modes.h"
#include "aead_aead.h"
#include "aead_kdf.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Library lifecycle                                                   */
/* ------------------------------------------------------------------ */

/*
 * Optional explicit initialisation.  Every entry point initialises the backend
 * dispatcher lazily, so calling this is never required; it exists so that a
 * caller can pay the CPUID cost at a deterministic point and observe a
 * self-test failure before any key is handled.
 *
 * Idempotent, may be called concurrently.  Returns AEAD_OK, or
 * AEAD_ERR_INTERNAL when a backend self-test fails.
 */
AEAD_API aead_status aead_init(void);

/* Run the built-in KATs of every compiled backend the CPU supports. */
AEAD_API aead_status aead_selftest_all(void);

/* ------------------------------------------------------------------ */
/* Algorithm registry                                                  */
/* ------------------------------------------------------------------ */

/*
 * Machine-readable description of one (cipher, mode) pair.  All pointers refer
 * to static storage and never need freeing.
 *
 * The registry's ORDER is append-only within a major version, so an index
 * obtained from aead_alg_get() keeps its meaning across MINOR releases.  That
 * is what makes index-based enumeration safe where a plain enum would not be
 * (audit finding C80).
 */
#define AEAD_ALG_AEAD           0x00000001u  /* AEAD construction            */
#define AEAD_ALG_ONE_SHOT       0x00000002u  /* one-shot API available       */
#define AEAD_ALG_STREAMING      0x00000004u  /* streaming API available      */
#define AEAD_ALG_IN_PLACE       0x00000008u  /* exact in-place supported     */
#define AEAD_ALG_VAR_TAG        0x00000010u  /* tag length selectable        */
#define AEAD_ALG_VAR_NONCE      0x00000020u  /* nonce length selectable      */
#define AEAD_ALG_SIMD           0x00000040u  /* has a SIMD backend           */
#define AEAD_ALG_DETERMINISTIC  0x00000080u  /* SIV family: no nonce needed  */
#define AEAD_ALG_TWO_KEY        0x00000100u  /* needs an aead_siv_key        */
#define AEAD_ALG_RAW_KEY        0x00000200u  /* needs a raw 32-byte key      */

typedef struct aead_alg_info {
    aead_cipher cipher;
    aead_mode   mode;
    const char *name;
    size_t      key_len;
    size_t      iv_len;         /* preferred nonce length; 0 if none        */
    size_t      block_len;      /* 16, 64, or 1 for stream constructions    */
    size_t      tag_len;        /* preferred tag length; 0 if not an AEAD   */
    uint32_t    flags;
} aead_alg_info;

/* Number of registered (cipher, mode) pairs; fixed for a given build. */
AEAD_API size_t aead_alg_count(void);

/* Fill *info for index 0..aead_alg_count()-1. */
AEAD_API aead_status aead_alg_get(size_t index, aead_alg_info *info);

/* Look up by name, case-insensitive; accepts the spellings in aead_alg_info.name
 * plus "AES128-GCM", "AES-128/GCM" and "chacha20-poly1305". */
AEAD_API aead_status aead_alg_find(const char *name, aead_alg_info *info);

#ifdef __cplusplus
} /* extern "C" */
#endif

/* ------------------------------------------------------------------ */
/* C++ RAII contract (header-only, zero overhead)                      */
/* ------------------------------------------------------------------ */

/*
 * The C API is the contract.  These wrappers add no linkage requirement and
 * exist so that C++ callers get correct zeroisation on every exit path.
 *
 *   R1  Ownership.  A wrapper owns exactly one context BY VALUE and destroys
 *       it by calling the matching aead_*_clear(), never by freeing.  No
 *       allocation ever occurs.
 *   R2  Move-only.  Move-constructible and move-assignable, non-copyable.  A
 *       move transfers the bytes and ZEROISES the source, so a moved-from
 *       object is safe to destroy and safe to re-initialise.
 *   R3  No exceptions.  No wrapper throws.  Init returns aead_status and must
 *       be checked.  A default-constructed wrapper is "not initialised": its
 *       context is all zero, so every operation returns AEAD_ERR_STATE.
 *   R4  Wipe on destruction.  The destructor calls clear() and THEN zeroises
 *       the raw bytes with a volatile loop: defence in depth against a single
 *       clear() bug, and cheaper than the schedule it is protecting.
 *   R5  Threading.  Not thread-safe for concurrent use of one object.  Distinct
 *       objects on distinct threads are safe.  Sharing a const key context is
 *       safe because every one-shot operation is const and writes only
 *       stack-local state (invariant I8).
 *   R6  ABI.  A wrapper embeds the context by value, so it must not cross an
 *       ABI change.  aead_check_abi() at startup is the guard.
 *   R7  Zero overhead is PROVEN at compile time: a static_assert in this header
 *       checks sizeof(wrapper) == AEAD_*_BYTES for every wrapper (audit
 *       finding C57).
 */

#ifdef __cplusplus

#include <cstddef>
#include <cstring>
#include <utility>

namespace aead {

/* Wipe an arbitrary buffer with the destructor's guarantee. */
inline void wipe(void *p, std::size_t len) noexcept
{
    volatile unsigned char *v = static_cast<volatile unsigned char *>(p);
    while (len-- != 0u) {
        *v++ = 0;
    }
}

template <typename Ctx, void (*Clear)(Ctx *), std::size_t Bytes>
class alignas(Ctx) ctx_owner {
public:
    ctx_owner() noexcept { zero(); }
    ~ctx_owner() noexcept { reset(); }

    ctx_owner(const ctx_owner &) = delete;
    ctx_owner &operator=(const ctx_owner &) = delete;

    ctx_owner(ctx_owner &&other) noexcept
    {
        std::memcpy(&ctx_, &other.ctx_, Bytes);
        other.zero();
    }

    ctx_owner &operator=(ctx_owner &&other) noexcept
    {
        if (this != &other) {
            reset();
            std::memcpy(&ctx_, &other.ctx_, Bytes);
            other.zero();
        }
        return *this;
    }

    Ctx *get() noexcept { return &ctx_; }
    const Ctx *get() const noexcept { return &ctx_; }
    Ctx &operator*() noexcept { return ctx_; }
    const Ctx &operator*() const noexcept { return ctx_; }

    /* Wipe and return to the "not initialised" state.  Idempotent. */
    void reset() noexcept
    {
        Clear(&ctx_);
        zero();
    }

private:
    void zero() noexcept { aead::wipe(&ctx_, sizeof(ctx_)); }

    Ctx ctx_;
};

typedef ctx_owner<aead_key, aead_key_clear, AEAD_KEY_BYTES> key;
typedef ctx_owner<aead_siv_key, aead_siv_key_clear, AEAD_SIV_KEY_BYTES> siv_key;
typedef ctx_owner<aead_stream_ctx, aead_stream_clear, AEAD_STREAM_CTX_BYTES>
    mode_stream;
typedef ctx_owner<aead_xts_ctx, aead_xts_clear, AEAD_XTS_CTX_BYTES> xts;
typedef ctx_owner<aead_cmac_ctx, aead_cmac_clear, AEAD_CMAC_CTX_BYTES> cmac;
typedef ctx_owner<aead_ghash_ctx, aead_ghash_clear, AEAD_GHASH_CTX_BYTES> ghash;
typedef ctx_owner<aead_polyval_ctx, aead_polyval_clear, AEAD_POLYVAL_CTX_BYTES>
    polyval;
typedef ctx_owner<aead_chacha20_ctx, aead_chacha20_clear, AEAD_CHACHA20_CTX_BYTES>
    chacha20;
typedef ctx_owner<aead_poly1305_ctx, aead_poly1305_clear, AEAD_POLY1305_CTX_BYTES>
    poly1305;
typedef ctx_owner<aead_gcm_stream, aead_gcm_stream_clear, AEAD_GCM_STREAM_BYTES>
    gcm_stream;
typedef ctx_owner<aead_ccm_stream, aead_ccm_stream_clear, AEAD_CCM_STREAM_BYTES>
    ccm_stream;
typedef ctx_owner<aead_eax_stream, aead_eax_stream_clear, AEAD_EAX_STREAM_BYTES>
    eax_stream;
typedef ctx_owner<aead_ocb_stream, aead_ocb_stream_clear, AEAD_OCB_STREAM_BYTES>
    ocb_stream;
typedef ctx_owner<aead_ccp_stream, aead_chacha20_poly1305_stream_clear,
                  AEAD_CCP_STREAM_BYTES> ccp_stream;
typedef ctx_owner<aead_sha256_ctx, aead_sha256_clear, AEAD_SHA256_CTX_BYTES>
    sha256;
typedef ctx_owner<aead_hmac_sha256_ctx, aead_hmac_sha256_clear,
                  AEAD_HMAC_SHA256_CTX_BYTES> hmac_sha256;
typedef ctx_owner<aead_hkdf_sha256_ctx, aead_hkdf_sha256_expand_clear,
                  AEAD_HKDF_SHA256_CTX_BYTES> hkdf_sha256;

/* R7: zero overhead, proven here so a reviewer does not have to measure it. */
static_assert(sizeof(aead::key) == AEAD_KEY_BYTES, "R7: key wrapper overhead");
static_assert(sizeof(aead::siv_key) == AEAD_SIV_KEY_BYTES, "R7: siv_key");
static_assert(sizeof(aead::mode_stream) == AEAD_STREAM_CTX_BYTES, "R7: stream");
static_assert(sizeof(aead::xts) == AEAD_XTS_CTX_BYTES, "R7: xts");
static_assert(sizeof(aead::cmac) == AEAD_CMAC_CTX_BYTES, "R7: cmac");
static_assert(sizeof(aead::ghash) == AEAD_GHASH_CTX_BYTES, "R7: ghash");
static_assert(sizeof(aead::polyval) == AEAD_POLYVAL_CTX_BYTES, "R7: polyval");
static_assert(sizeof(aead::chacha20) == AEAD_CHACHA20_CTX_BYTES, "R7: chacha20");
static_assert(sizeof(aead::poly1305) == AEAD_POLY1305_CTX_BYTES, "R7: poly1305");
static_assert(sizeof(aead::gcm_stream) == AEAD_GCM_STREAM_BYTES, "R7: gcm");
static_assert(sizeof(aead::ccm_stream) == AEAD_CCM_STREAM_BYTES, "R7: ccm");
static_assert(sizeof(aead::eax_stream) == AEAD_EAX_STREAM_BYTES, "R7: eax");
static_assert(sizeof(aead::ocb_stream) == AEAD_OCB_STREAM_BYTES, "R7: ocb");
static_assert(sizeof(aead::ccp_stream) == AEAD_CCP_STREAM_BYTES, "R7: ccp");
static_assert(sizeof(aead::sha256) == AEAD_SHA256_CTX_BYTES, "R7: sha256");
static_assert(sizeof(aead::hmac_sha256) == AEAD_HMAC_SHA256_CTX_BYTES, "R7: hmac");
static_assert(sizeof(aead::hkdf_sha256) == AEAD_HKDF_SHA256_CTX_BYTES, "R7: hkdf");

} /* namespace aead */

#endif /* __cplusplus */

#endif /* AEAD_H_INCLUDED */
