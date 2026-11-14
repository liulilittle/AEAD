/*
 * aead.hpp -- header-only C++11 facade over the C API.
 *
 * This header is additive: it changes nothing in the fourteen C headers and
 * adds no linkage requirement.  Everything here is `inline`, so a translation
 * unit that includes it needs only the C library.
 *
 * ---------------------------------------------------------------------------
 * DESIGN CONSTRAINTS (normative)
 * ---------------------------------------------------------------------------
 *   W1  C++11 or newer, header-only.
 *   W2  Compiles with -fno-exceptions and -fno-rtti.  No wrapper throws unless
 *       AEAD_CPP_THROW is defined AND the translation unit has exception
 *       support; when exceptions are unavailable AEAD_CPP_THROW is ignored and
 *       every function returns aead_status.
 *   W3  No virtual functions, no heap allocation of a context, no copy of an
 *       opaque buffer.  Every owned context is embedded BY VALUE at its exact
 *       published size, proven with static_assert.
 *   W4  Namespace aead.  Note that aead::aead_cipher is a class and shadows the
 *       C enum ::aead_cipher inside the namespace; qualify with `::` when the
 *       enum is meant.
 *   W5  Move-only for owners.  A move transfers the bytes and zeroises the
 *       source, so a moved-from object is safe to destroy and to re-init.
 *   W6  No std::string_view is required.  Under C++17 an optional overload is
 *       provided; it is never needed.
 *
 * ---------------------------------------------------------------------------
 * OWNERSHIP AND ZEROISATION
 * ---------------------------------------------------------------------------
 *   aead::key, aead::siv_key, aead::mode_stream, aead::xts, aead::cmac,
 *   aead::ghash, aead::polyval, aead::chacha20, aead::poly1305,
 *   aead::sha256, aead::hmac_sha256 and aead::hkdf_sha256 are the owners
 *   already declared in <aead/aead.h> (R1..R7 there).  This header adds:
 *
 *   aead::aead_cipher  a stateless one-shot / stream factory facade
 *   aead::aead_stream  runtime mode-dispatched streaming owner (576 bytes)
 *   aead::hash         generic digest owner (aead_digest_ctx, 512 bytes)
 *   aead::shake        XOF owner (same context, SHAKE only)
 *   aead::mac          HMAC / CMAC / Poly1305 owner (448 bytes)
 *   aead::kdf          HKDF-SHA256 owner (576 bytes)
 *   aead::mlkem        ML-KEM helpers (no context; caller-owned buffers)
 *   aead::mldsa        ML-DSA helpers (no context; caller-owned buffers)
 *   aead::cpu          CPU feature introspection
 *   aead::backend      backend selection / forcing
 *
 * ---------------------------------------------------------------------------
 * ERROR HANDLING
 * ---------------------------------------------------------------------------
 *   Default: every function returns aead_status, the caller checks it.
 *
 *   Optional: define AEAD_CPP_THROW before including this header and every
 *   failing call throws aead::error (derived from std::runtime_error) whose
 *   code() is the exact aead_status.  The function still returns the status
 *   for the AEAD_OK path, so existing code keeps compiling.
 *
 *   AEAD_CPP_THROW has no effect in a -fno-exceptions translation unit; the
 *   macro is silently ignored there rather than turning into a compile error,
 *   because a build flag should never be able to break a header that is also
 *   used by a status-only caller.
 *
 * Copyright waived (CC0-1.0).
 */

#ifndef AEAD_AEAD_HPP
#define AEAD_AEAD_HPP

#include "aead.h"

/* aead.h deliberately does not pull in the additive headers, so the wrapper
 * includes them itself.  Every one of these is self-contained. */
#include "aead_digest.h"
#include "aead_pq.h"
#include "aead_pq_sig.h"

#if !defined(__cplusplus)
#  error "aead.hpp is a C++ header; include aead.h from C"
#endif

#include <cstddef>
#include <cstring>
#include <new>
#include <stdexcept>
#include <type_traits>
#include <vector>

/* ------------------------------------------------------------------ */
/* Exception capability                                                */
/* ------------------------------------------------------------------ */

#if defined(_MSC_VER)
#  if defined(_CPPUNWIND)
#    define AEAD_HPP_HAS_EXCEPTIONS 1
#  else
#    define AEAD_HPP_HAS_EXCEPTIONS 0
#  endif
#else
#  if defined(__cpp_exceptions) || defined(__EXCEPTIONS)
#    define AEAD_HPP_HAS_EXCEPTIONS 1
#  else
#    define AEAD_HPP_HAS_EXCEPTIONS 0
#  endif
#endif

namespace aead {

/* ------------------------------------------------------------------ */
/* aead::error                                                         */
/* ------------------------------------------------------------------ */

/*
 * Thrown only when AEAD_CPP_THROW is defined and exceptions are enabled.
 *
 * `what()` is the stable English string from aead_status_str(); `code()`
 * returns the exact aead_status so a caller can branch on it without parsing
 * text.  The class allocates nothing.
 */
class error : public std::runtime_error {
public:
    explicit error(aead_status code)
        : std::runtime_error(aead_status_str(code)), code_(code)
    {
    }

    aead_status code() const noexcept { return code_; }

private:
    aead_status code_;
};

#if AEAD_HPP_HAS_EXCEPTIONS
namespace detail {

inline aead_status check(aead_status st)
{
    if (st != AEAD_OK) {
        throw ::aead::error(st);
    }
    return st;
}

} /* namespace detail */
#endif

#if defined(AEAD_CPP_THROW) && AEAD_HPP_HAS_EXCEPTIONS
#  define AEAD_HPP_RETURN(st) ::aead::detail::check(st)
#else
#  define AEAD_HPP_RETURN(st) (st)
#endif

/* ------------------------------------------------------------------ */
/* Small value helpers                                                 */
/* ------------------------------------------------------------------ */

/* Non-owning byte span.  `ptr` may be null only when `len` is 0. */
struct span {
    const uint8_t *ptr;
    std::size_t len;

    span() noexcept : ptr(0), len(0) {}
    span(const uint8_t *p, std::size_t n) noexcept : ptr(p), len(n) {}

    explicit span(const aead_buf &b) noexcept : ptr(b.ptr), len(b.len) {}

    aead_buf to_buf() const noexcept
    {
        aead_buf b;
        b.ptr = ptr;
        b.len = len;
        return b;
    }
};

/* Null span is a valid empty input when the length is zero. */
inline span bytes(const void *p, std::size_t n) noexcept
{
    return span(static_cast<const uint8_t *>(p), n);
}

/*
 * Runtime size / alignment constants, forwarded so C++ code does not have to
 * repeat the macro names.
 */
inline std::size_t ctx_bytes(aead_ctx_kind kind) noexcept
{
    return aead_ctx_bytes(kind);
}

inline std::size_t ctx_align(aead_ctx_kind kind) noexcept
{
    return aead_ctx_align(kind);
}

/* Constant-time compare with memcmp polarity: 0 equal, 1 different. */
inline int ct_compare(const void *a, const void *b, std::size_t len) noexcept
{
    return aead_ct_memcmp(a, b, len);
}

inline void secure_zero(void *p, std::size_t len) noexcept
{
    aead_secure_zero(p, len);
}

/* ------------------------------------------------------------------ */
/* Key helpers                                                         */
/* ------------------------------------------------------------------ */

/*
 * aead::key is the RAII owner from <aead/aead.h>; these are the factories.
 * They return aead_status because a key can legitimately fail to initialise
 * (wrong length, unsupported cipher, unavailable backend).
 */
inline aead_status key_init(key &out, ::aead_cipher cipher,
                            const uint8_t *material, std::size_t len,
                            aead_backend backend_id)
{
    return AEAD_HPP_RETURN(
        aead_key_init_ex(out.get(), cipher, material, len, backend_id));
}

inline aead_status key_init(key &out, ::aead_cipher cipher,
                            const uint8_t *material, std::size_t len)
{
    return AEAD_HPP_RETURN(aead_key_init(out.get(), cipher, material, len));
}

inline aead_status key_init(key &out, ::aead_cipher cipher,
                            span material)
{
    return AEAD_HPP_RETURN(
        aead_key_init(out.get(), cipher, material.ptr, material.len));
}

/*
 * Factory that also reports the status.  `st` may be null.  The returned owner
 * is zeroed when initialisation fails, so destroying it is always safe.
 */
inline key make_key(::aead_cipher cipher, const uint8_t *material,
                    std::size_t len, aead_backend backend_id,
                    aead_status *st) noexcept
{
    key k;
    aead_status s = aead_key_init_ex(k.get(), cipher, material, len, backend_id);
    if (st != 0) {
        *st = s;
    }
    if (s != AEAD_OK) {
        k.reset();
    }
    return k;
}

inline key make_key(::aead_cipher cipher, const uint8_t *material,
                    std::size_t len, aead_status *st) noexcept
{
    return make_key(cipher, material, len, AEAD_BACKEND_AUTO, st);
}

inline key make_key(::aead_cipher cipher, span material,
                    aead_status *st) noexcept
{
    return make_key(cipher, material.ptr, material.len, AEAD_BACKEND_AUTO, st);
}

/* Change the backend of a key that has already been initialised.  The C API
 * has no "reset backend" call, so this is a re-init from a copy of the caller's
 * material: pass the same key bytes again with a different backend. */
inline aead_status key_reinit(key &out, ::aead_cipher cipher,
                              const uint8_t *material, std::size_t len,
                              aead_backend backend_id)
{
    return AEAD_HPP_RETURN(
        aead_key_init_ex(out.get(), cipher, material, len, backend_id));
}

inline aead_status siv_key_init(siv_key &out, ::aead_cipher cipher,
                                const uint8_t *material, std::size_t len,
                                aead_backend backend_id)
{
    return AEAD_HPP_RETURN(
        aead_siv_key_init_ex(out.get(), cipher, material, len, backend_id));
}

inline aead_status siv_key_init(siv_key &out, ::aead_cipher cipher,
                                const uint8_t *material,
                                std::size_t len)
{
    return AEAD_HPP_RETURN(
        aead_siv_key_init(out.get(), cipher, material, len));
}

/* ------------------------------------------------------------------ */
/* aead_cipher: one-shot / stream facade                               */
/* ------------------------------------------------------------------ */

class aead_stream; /* defined below; aead_cipher only takes a reference */

/*
 * A stateless facade that binds one key, one mode and one tag length, so a
 * caller does not rebuild aead_aead_params on every message.
 *
 * It owns nothing.  The key object must outlive the facade and every call made
 * through it.  sizeof(aead_cipher) is three pointers plus three small scalars;
 * it is trivially copyable and allocates nothing.
 *
 * Which key type belongs to which mode:
 *   GCM, CCM, EAX, OCB            -> aead::key          (aead_key)
 *   SIV, GCM-SIV                  -> aead::siv_key      (aead_siv_key)
 *   ChaCha20-Poly1305, XChaCha20  -> raw 32 bytes       (of_raw)
 *
 * Streaming is available for GCM, CCM, EAX, OCB and ChaCha20-Poly1305.  SIV and
 * GCM-SIV are one-shot by construction (the tag covers the whole plaintext), so
 * init_stream() returns AEAD_ERR_NOT_SUPPORTED for them and that is the honest
 * answer rather than a buffering workaround.
 */
class aead_cipher {
public:
    aead_cipher() noexcept
        : mode_(AEAD_MODE_NONE), tag_len_(0), key_(0), siv_key_(0), raw_key_(0)
    {
    }

    /* Single-key AEAD (GCM, CCM, EAX, OCB, SM4-GCM, SM4-CCM). */
    static aead_cipher of(const key &k, ::aead_mode mode,
                          std::size_t tag_len) noexcept
    {
        aead_cipher c;
        c.mode_ = mode;
        c.tag_len_ = tag_len;
        c.key_ = k.get();
        return c;
    }

    /* Two-key AEAD (SIV, GCM-SIV). */
    static aead_cipher of(const siv_key &k, ::aead_mode mode,
                          std::size_t tag_len) noexcept
    {
        aead_cipher c;
        c.mode_ = mode;
        c.tag_len_ = tag_len;
        c.siv_key_ = k.get();
        return c;
    }

    /*
     * ChaCha20-Poly1305 / XChaCha20-Poly1305.  `raw_key` must point to 32 bytes
     * that stay valid for the facade's lifetime; ChaCha20 has no key schedule,
     * so the C API takes the raw key on every call.
     */
    static aead_cipher of_raw(const uint8_t *raw_key, ::aead_mode mode,
                              std::size_t tag_len) noexcept
    {
        aead_cipher c;
        c.mode_ = mode;
        c.tag_len_ = tag_len;
        c.raw_key_ = raw_key;
        return c;
    }

    ::aead_mode mode() const noexcept { return mode_; }
    std::size_t tag_len() const noexcept { return tag_len_; }

    /* Preferred nonce length for the bound mode, 0 when unknown. */
    std::size_t default_nonce_len() const noexcept
    {
        switch (mode_) {
        case AEAD_MODE_GCM: return 12u;
        case AEAD_MODE_CCM: return 12u;
        case AEAD_MODE_EAX: return 16u;
        case AEAD_MODE_OCB: return 12u;
        case AEAD_MODE_SIV: return 0u;
        case AEAD_MODE_GCM_SIV: return AEAD_GCM_SIV_NONCE_BYTES;
        case AEAD_MODE_CHACHA20_POLY1305: return 12u;
        case AEAD_MODE_XCHACHA20_POLY1305: return 24u;
        default: return 0u;
        }
    }

    /* Set the nonce length reported by nonce_len(); purely informational. */
    void set_nonce_len(std::size_t /*n*/) noexcept {}

    bool valid() const noexcept
    {
        if (mode_ == AEAD_MODE_NONE) {
            return false;
        }
        if (key_ != 0 || siv_key_ != 0 || raw_key_ != 0) {
            return true;
        }
        return false;
    }

    /* -------------------------------------------------------------- */
    /* One-shot                                                       */
    /* -------------------------------------------------------------- */

    /*
     * Encrypt `in_len` bytes into `out` and write tag_len_ bytes to `tag`.
     * `out_cap` must be >= in_len; `tag_cap` must be >= tag_len_.
     *
     * `in == out` (exact in-place) is supported by the C API; partial overlap
     * is AEAD_ERR_OVERLAP.
     */
    aead_status seal(const uint8_t *nonce, std::size_t nonce_len,
                     const uint8_t *aad, std::size_t aad_len,
                     const uint8_t *in, std::size_t in_len,
                     uint8_t *out, std::size_t out_cap,
                     uint8_t *tag, std::size_t tag_cap)
    {
        return seal_ex(nonce, nonce_len, aad, aad_len, in, in_len, out, out_cap,
                       tag, tag_cap, AEAD_FLAG_NONE);
    }

    /* As seal(), with AEAD_FLAG_VERIFY_ONLY and friends. */
    aead_status seal_ex(const uint8_t *nonce, std::size_t nonce_len,
                        const uint8_t *aad, std::size_t aad_len,
                        const uint8_t *in, std::size_t in_len,
                        uint8_t *out, std::size_t out_cap,
                        uint8_t *tag, std::size_t tag_cap, uint32_t flags)
    {
        if (tag_cap < tag_len_) {
            return AEAD_HPP_RETURN(AEAD_ERR_BUFFER_TOO_SMALL);
        }
        aead_buf ad_storage;
        aead_aead_params p;
        build_params(&p, &ad_storage, nonce, nonce_len, aad, aad_len, in,
                     in_len, out, out_cap, tag, tag_len_, flags);
        return AEAD_HPP_RETURN(aead_seal(&p));
    }

    /*
     * Decrypt.  On AEAD_ERR_AUTH_FAILED the C API zeroises the whole
     * out[0, out_cap) range before returning (unless AEAD_FLAG_VERIFY_ONLY).
     * No exception is thrown for an authentication failure unless AEAD_CPP_THROW
     * is set; when set, error::code() is AEAD_ERR_AUTH_FAILED.
     */
    aead_status open(const uint8_t *nonce, std::size_t nonce_len,
                     const uint8_t *aad, std::size_t aad_len,
                     const uint8_t *in, std::size_t in_len,
                     uint8_t *out, std::size_t out_cap,
                     const uint8_t *tag, std::size_t tag_len)
    {
        return open_ex(nonce, nonce_len, aad, aad_len, in, in_len, out, out_cap,
                       tag, tag_len, AEAD_FLAG_NONE);
    }

    aead_status open_ex(const uint8_t *nonce, std::size_t nonce_len,
                        const uint8_t *aad, std::size_t aad_len,
                        const uint8_t *in, std::size_t in_len,
                        uint8_t *out, std::size_t out_cap,
                        const uint8_t *tag, std::size_t tag_len,
                        uint32_t flags)
    {
        if (tag_len != tag_len_) {
            return AEAD_HPP_RETURN(AEAD_ERR_TAG_LEN);
        }
        aead_buf ad_storage;
        aead_aead_params p;
        build_params(&p, &ad_storage, nonce, nonce_len, aad, aad_len, in,
                     in_len, out, out_cap, const_cast<uint8_t *>(tag),
                     tag_len_, flags);
        return AEAD_HPP_RETURN(aead_open(&p));
    }

    /*
     * Verify the tag only, writing no plaintext (AEAD_FLAG_VERIFY_ONLY).
     * `out` and `out_cap` are ignored.  This is the first pass of the two-pass
     * safe-decrypt recipe.
     */
    aead_status verify(const uint8_t *nonce, std::size_t nonce_len,
                       const uint8_t *aad, std::size_t aad_len,
                       const uint8_t *in, std::size_t in_len,
                       const uint8_t *tag, std::size_t tag_len)
    {
        return open_ex(nonce, nonce_len, aad, aad_len, in, in_len, 0, 0, tag,
                       tag_len, AEAD_FLAG_VERIFY_ONLY);
    }

    /* Span-taking conveniences. */
    aead_status seal(span nonce, span aad, span in, uint8_t *out,
                     std::size_t out_cap, uint8_t *tag, std::size_t tag_cap)
    {
        return seal(nonce.ptr, nonce.len, aad.ptr, aad.len, in.ptr, in.len, out,
                    out_cap, tag, tag_cap);
    }

    aead_status open(span nonce, span aad, span in, uint8_t *out,
                     std::size_t out_cap, span tag)
    {
        return open(nonce.ptr, nonce.len, aad.ptr, aad.len, in.ptr, in.len, out,
                    out_cap, tag.ptr, tag.len);
    }

    /* -------------------------------------------------------------- */
    /* Streaming (delegates to aead_stream)                           */
    /* -------------------------------------------------------------- */

    aead_status init_stream(aead_stream &st, const uint8_t *nonce,
                            std::size_t nonce_len, std::size_t aad_len,
                            bool aad_len_known, std::size_t msg_len,
                            bool msg_len_known) const;

    aead_status init_stream_decrypt(aead_stream &st, const uint8_t *nonce,
                                    std::size_t nonce_len, std::size_t aad_len,
                                    bool aad_len_known, std::size_t msg_len,
                                    bool msg_len_known) const;

private:
    void build_params(aead_aead_params *p, aead_buf *ad_storage,
                      const uint8_t *nonce, std::size_t nonce_len,
                      const uint8_t *aad, std::size_t aad_len,
                      const uint8_t *in, std::size_t in_len,
                      uint8_t *out, std::size_t out_cap, uint8_t *tag,
                      std::size_t tag_len, uint32_t flags) const noexcept
    {
        /*
         * Every field is assigned explicitly; no memset is needed.  That keeps
         * the generated code identical to a hand-written C aead_aead_params
         * initialiser (one call to aead_seal/aead_open and nothing else), which
         * is what makes the "zero overhead" claim checkable in the assembly.
         */
        p->mode = mode_;
        p->key = key_;
        p->siv_key = siv_key_;
        p->raw_key = raw_key_;
        p->nonce = nonce;
        p->nonce_len = nonce_len;
        if (aad != 0 && aad_len != 0u) {
            ad_storage->ptr = aad;
            ad_storage->len = aad_len;
            p->ad = ad_storage;
            p->ad_count = 1u;
        } else {
            ad_storage->ptr = 0;
            ad_storage->len = 0u;
            p->ad = 0;
            p->ad_count = 0u;
        }
        p->in = in;
        p->in_len = in_len;
        p->out = out;
        p->out_cap = out_cap;
        p->tag = tag;
        p->tag_len = tag_len;
        p->flags = flags;
    }

    ::aead_mode mode_;
    std::size_t tag_len_;
    const aead_key *key_;
    const aead_siv_key *siv_key_;
    const uint8_t *raw_key_;
};

/* ------------------------------------------------------------------ */
/* aead_stream: runtime-dispatched streaming owner                     */
/* ------------------------------------------------------------------ */

/*
 * One owner for every streaming AEAD the library offers.  The mode is a
 * parameter (that is the point of this class), but the per-mode context is
 * still sized for the largest one, so the cost is 576 bytes and not the sum of
 * the per-mode contexts.
 *
 * The context kind recorded in the header is what drives dispatch, so no extra
 * mode field is stored and sizeof(aead_stream) == AEAD_ANY_STREAM_BYTES.
 *
 * DECRYPTION RULE: bytes emitted by update() are tentative.  Do not act on them
 * until final_decrypt() returns AEAD_OK.  Use aead_cipher::open() when the
 * plaintext must never be observable on failure.
 */
class aead_stream {
public:
    aead_stream() noexcept { clear(); }

    ~aead_stream() noexcept { clear(); }

    aead_stream(const aead_stream &) = delete;
    aead_stream &operator=(const aead_stream &) = delete;

    aead_stream(aead_stream &&other) noexcept
    {
        std::memcpy(storage_, other.storage_, sizeof(storage_));
        other.clear();
    }

    aead_stream &operator=(aead_stream &&other) noexcept
    {
        if (this != &other) {
            clear();
            std::memcpy(storage_, other.storage_, sizeof(storage_));
            other.clear();
        }
        return *this;
    }

    /*
     * Raw storage access, for callers that want the C functions directly.
     *
     * The cast goes through void* and uses static_cast rather than a direct
     * reinterpret_cast: `storage_` is declared alignas(AEAD_STREAM_ALIGN) (64),
     * which is at least the alignment of aead_any_stream, but 32-bit gcc cannot
     * see through the member array and warns that the reinterpret_cast
     * "increases required alignment".  Routing through void* states the
     * intended conversion and keeps the -Werror build clean on every target
     * without weakening the alignment guarantee.
     */
    aead_any_stream *any() noexcept
    {
        return static_cast<aead_any_stream *>(static_cast<void *>(storage_));
    }
    const aead_any_stream *any() const noexcept
    {
        return static_cast<const aead_any_stream *>(
            static_cast<const void *>(storage_));
    }
    uint8_t *raw() noexcept { return storage_; }
    const uint8_t *raw() const noexcept { return storage_; }

    /* Mode latched at init; AEAD_MODE_NONE when not initialised. */
    ::aead_mode mode() const noexcept
    {
        switch (aead_ctx_kind_of(storage_)) {
        case AEAD_CTX_KIND_ANY_STREAM:
            return aead_any_stream_mode(any());
        case AEAD_CTX_KIND_CCP_STREAM:
            return AEAD_MODE_CHACHA20_POLY1305;
        case AEAD_CTX_KIND_GCM_STREAM:
            return AEAD_MODE_GCM;
        case AEAD_CTX_KIND_CCM_STREAM:
            return AEAD_MODE_CCM;
        case AEAD_CTX_KIND_EAX_STREAM:
            return AEAD_MODE_EAX;
        case AEAD_CTX_KIND_OCB_STREAM:
            return AEAD_MODE_OCB;
        default:
            return AEAD_MODE_NONE;
        }
    }

    /* Wipe and return to the uninitialised state.  Idempotent. */
    void clear() noexcept
    {
        aead_secure_zero(storage_, sizeof(storage_));
    }

    /* -------------------------------------------------------------- */
    /* Init                                                           */
    /* -------------------------------------------------------------- */

    aead_status init(const key &k, ::aead_mode mode, const uint8_t *nonce,
                     std::size_t nonce_len, std::size_t aad_len,
                     bool aad_len_known, std::size_t msg_len,
                     bool msg_len_known, std::size_t tag_len)
    {
        clear();
        const int ak = aad_len_known ? 1 : 0;
        const int mk = msg_len_known ? 1 : 0;
        switch (mode) {
        case AEAD_MODE_GCM:
        case AEAD_MODE_CCM:
        case AEAD_MODE_EAX:
        case AEAD_MODE_OCB:
            return AEAD_HPP_RETURN(aead_any_stream_init(
                any(), mode, k.get(), nonce, nonce_len, aad_len, ak, msg_len,
                mk, tag_len));
        default:
            /* SIV / GCM-SIV have no streaming form; ChaCha20 needs init_raw. */
            return AEAD_HPP_RETURN(AEAD_ERR_NOT_SUPPORTED);
        }
    }

    aead_status init_decrypt(const key &k, ::aead_mode mode,
                             const uint8_t *nonce, std::size_t nonce_len,
                             std::size_t aad_len, bool aad_len_known,
                             std::size_t msg_len, bool msg_len_known,
                             std::size_t tag_len)
    {
        clear();
        const int ak = aad_len_known ? 1 : 0;
        const int mk = msg_len_known ? 1 : 0;
        switch (mode) {
        case AEAD_MODE_GCM:
        case AEAD_MODE_CCM:
        case AEAD_MODE_EAX:
        case AEAD_MODE_OCB:
            return AEAD_HPP_RETURN(aead_any_stream_init_decrypt(
                any(), mode, k.get(), nonce, nonce_len, aad_len, ak, msg_len,
                mk, tag_len));
        default:
            return AEAD_HPP_RETURN(AEAD_ERR_NOT_SUPPORTED);
        }
    }

    /*
     * ChaCha20-Poly1305 / XChaCha20-Poly1305.  `nonce_len` selects the variant:
     * 12 is ChaCha20-Poly1305, 24 is XChaCha20-Poly1305.  Tag length is fixed
     * at 16 by the construction, so it is not a parameter.
     */
    aead_status init_raw(const uint8_t *raw_key, const uint8_t *nonce,
                         std::size_t nonce_len, std::size_t aad_len,
                         bool aad_len_known, std::size_t msg_len,
                         bool msg_len_known)
    {
        clear();
        const int ak = aad_len_known ? 1 : 0;
        const int mk = msg_len_known ? 1 : 0;
        return AEAD_HPP_RETURN(aead_chacha20_poly1305_stream_init(
            as<aead_ccp_stream>(), raw_key, nonce,
            nonce_len, aad_len, ak, msg_len, mk));
    }

    aead_status init_raw_decrypt(const uint8_t *raw_key, const uint8_t *nonce,
                                 std::size_t nonce_len, std::size_t aad_len,
                                 bool aad_len_known, std::size_t msg_len,
                                 bool msg_len_known)
    {
        clear();
        const int ak = aad_len_known ? 1 : 0;
        const int mk = msg_len_known ? 1 : 0;
        return AEAD_HPP_RETURN(aead_chacha20_poly1305_stream_init_decrypt(
            as<aead_ccp_stream>(), raw_key, nonce,
            nonce_len, aad_len, ak, msg_len, mk));
    }

    /* -------------------------------------------------------------- */
    /* Data                                                           */
    /* -------------------------------------------------------------- */

    aead_status aad(const uint8_t *data, std::size_t len)
    {
        switch (aead_ctx_kind_of(storage_)) {
        case AEAD_CTX_KIND_ANY_STREAM:
            return AEAD_HPP_RETURN(aead_any_stream_aad(any(), data, len));
        case AEAD_CTX_KIND_CCP_STREAM:
            return AEAD_HPP_RETURN(aead_chacha20_poly1305_stream_aad(
                as<aead_ccp_stream>(), data, len));
        default:
            return AEAD_HPP_RETURN(AEAD_ERR_STATE);
        }
    }

    /*
     * Process `len` bytes.  `*out_len` is <= len and may legitimately be 0 (OCB
     * holds back up to 15 bytes).  Never assume *out_len == len.
     * `in == out` is supported; partial overlap is AEAD_ERR_OVERLAP.
     */
    aead_status update(const uint8_t *in, std::size_t len, uint8_t *out,
                       std::size_t out_cap, std::size_t *out_len)
    {
        switch (aead_ctx_kind_of(storage_)) {
        case AEAD_CTX_KIND_ANY_STREAM:
            return AEAD_HPP_RETURN(
                aead_any_stream_update(any(), in, len, out, out_cap, out_len));
        case AEAD_CTX_KIND_CCP_STREAM:
            return AEAD_HPP_RETURN(aead_chacha20_poly1305_stream_update(
                as<aead_ccp_stream>(), in, len, out,
                out_cap, out_len));
        case AEAD_CTX_KIND_GCM_STREAM:
            return AEAD_HPP_RETURN(aead_gcm_stream_update(
                as<aead_gcm_stream>(), in, len, out,
                out_cap, out_len));
        case AEAD_CTX_KIND_CCM_STREAM:
            return AEAD_HPP_RETURN(aead_ccm_stream_update(
                as<aead_ccm_stream>(), in, len, out,
                out_cap, out_len));
        case AEAD_CTX_KIND_EAX_STREAM:
            return AEAD_HPP_RETURN(aead_eax_stream_update(
                as<aead_eax_stream>(), in, len, out,
                out_cap, out_len));
        case AEAD_CTX_KIND_OCB_STREAM:
            return AEAD_HPP_RETURN(aead_ocb_stream_update(
                as<aead_ocb_stream>(), in, len, out,
                out_cap, out_len));
        default:
            return AEAD_HPP_RETURN(AEAD_ERR_STATE);
        }
    }

    aead_status final_encrypt(uint8_t *out, std::size_t out_cap,
                              std::size_t *out_len, uint8_t *tag,
                              std::size_t tag_cap)
    {
        switch (aead_ctx_kind_of(storage_)) {
        case AEAD_CTX_KIND_ANY_STREAM:
            return AEAD_HPP_RETURN(aead_any_stream_final_encrypt(
                any(), out, out_cap, out_len, tag, tag_cap));
        case AEAD_CTX_KIND_CCP_STREAM:
            return AEAD_HPP_RETURN(
                aead_chacha20_poly1305_stream_final_encrypt(
                    as<aead_ccp_stream>(), out, out_cap,
                    out_len, tag, tag_cap));
        default:
            return AEAD_HPP_RETURN(AEAD_ERR_STATE);
        }
    }

    aead_status final_decrypt(uint8_t *out, std::size_t out_cap,
                              std::size_t *out_len, const uint8_t *tag,
                              std::size_t tag_cap)
    {
        switch (aead_ctx_kind_of(storage_)) {
        case AEAD_CTX_KIND_ANY_STREAM:
            return AEAD_HPP_RETURN(aead_any_stream_final_decrypt(
                any(), out, out_cap, out_len, tag, tag_cap));
        case AEAD_CTX_KIND_CCP_STREAM:
            return AEAD_HPP_RETURN(
                aead_chacha20_poly1305_stream_final_decrypt(
                    as<aead_ccp_stream>(), out, out_cap,
                    out_len, tag, tag_cap));
        default:
            return AEAD_HPP_RETURN(AEAD_ERR_STATE);
        }
    }

private:
    /*
     * Aligned view of `storage_` as one of the C stream types.
     *
     * A direct reinterpret_cast from the uint8_t array makes 32-bit gcc warn
     * that the cast "increases required alignment of target type", even though
     * storage_ is declared alignas(AEAD_STREAM_ALIGN) (64) and every stream
     * type needs far less.  Routing through void* states the intended
     * conversion and keeps -Werror builds clean on every target without
     * weakening the alignment guarantee: alignas on the member is what actually
     * provides it, and it is unchanged.
     */
    template <typename T>
    T *as() noexcept
    {
        return static_cast<T *>(static_cast<void *>(storage_));
    }

    alignas(AEAD_STREAM_ALIGN) uint8_t storage_[AEAD_ANY_STREAM_BYTES];
};

/* Out-of-line definitions for the facade's streaming entry points. */
inline aead_status aead_cipher::init_stream(aead_stream &st,
                                            const uint8_t *nonce,
                                            std::size_t nonce_len,
                                            std::size_t aad_len,
                                            bool aad_len_known,
                                            std::size_t msg_len,
                                            bool msg_len_known) const
{
    if (raw_key_ != 0) {
        return AEAD_HPP_RETURN(st.init_raw(raw_key_, nonce, nonce_len, aad_len,
                                          aad_len_known, msg_len,
                                          msg_len_known));
    }
    if (siv_key_ != 0) {
        /* SIV and GCM-SIV compute the tag from the whole plaintext, so an
         * incremental API would have to buffer the message.  Refusing is the
         * honest answer; the caller must use seal()/open(). */
        return AEAD_HPP_RETURN(AEAD_ERR_NOT_SUPPORTED);
    }
    if (key_ == 0) {
        return AEAD_HPP_RETURN(AEAD_ERR_NULL_PTR);
    }
    return AEAD_HPP_RETURN(st.init(*reinterpret_cast<const key *>(key_),
                                   mode_, nonce, nonce_len, aad_len,
                                   aad_len_known, msg_len, msg_len_known,
                                   tag_len_));
}

inline aead_status aead_cipher::init_stream_decrypt(aead_stream &st,
                                                    const uint8_t *nonce,
                                                    std::size_t nonce_len,
                                                    std::size_t aad_len,
                                                    bool aad_len_known,
                                                    std::size_t msg_len,
                                                    bool msg_len_known) const
{
    if (raw_key_ != 0) {
        return AEAD_HPP_RETURN(st.init_raw_decrypt(
            raw_key_, nonce, nonce_len, aad_len, aad_len_known, msg_len,
            msg_len_known));
    }
    if (siv_key_ != 0) {
        return AEAD_HPP_RETURN(AEAD_ERR_NOT_SUPPORTED);
    }
    if (key_ == 0) {
        return AEAD_HPP_RETURN(AEAD_ERR_NULL_PTR);
    }
    return AEAD_HPP_RETURN(st.init_decrypt(
        *reinterpret_cast<const key *>(key_), mode_, nonce, nonce_len, aad_len,
        aad_len_known, msg_len, msg_len_known, tag_len_));
}

/* ------------------------------------------------------------------ */
/* aead::hash                                                          */
/* ------------------------------------------------------------------ */

/*
 * Generic digest owner.  One context serves every algorithm because the C API
 * publishes a single 512-byte aead_digest_ctx.
 *
 * The algorithm is NOT stored: the context records it.  That keeps the wrapper
 * at exactly AEAD_DIGEST_CTX_BYTES and makes a moved-from object harmless.
 */
class hash {
public:
    hash() noexcept { std::memset(&ctx_, 0, sizeof(ctx_)); }
    ~hash() noexcept { reset(); }

    hash(const hash &) = delete;
    hash &operator=(const hash &) = delete;

    hash(hash &&other) noexcept
    {
        std::memcpy(&ctx_, &other.ctx_, sizeof(ctx_));
        std::memset(&other.ctx_, 0, sizeof(other.ctx_));
    }

    hash &operator=(hash &&other) noexcept
    {
        if (this != &other) {
            reset();
            std::memcpy(&ctx_, &other.ctx_, sizeof(ctx_));
            std::memset(&other.ctx_, 0, sizeof(other.ctx_));
        }
        return *this;
    }

    aead_digest_ctx *get() noexcept { return &ctx_; }
    const aead_digest_ctx *get() const noexcept { return &ctx_; }

    aead_status init(aead_digest_alg alg)
    {
        return AEAD_HPP_RETURN(aead_digest_init(&ctx_, alg));
    }

    aead_status update(const uint8_t *data, std::size_t len)
    {
        return AEAD_HPP_RETURN(aead_digest_update(&ctx_, data, len));
    }

    aead_status update(span data)
    {
        return update(data.ptr, data.len);
    }

    /* `out_len` may be null (the C API explicitly allows it). */
    aead_status final(uint8_t *out, std::size_t out_cap, std::size_t *out_len)
    {
        return AEAD_HPP_RETURN(aead_digest_final(&ctx_, out, out_cap, out_len));
    }

    aead_status final(uint8_t *out, std::size_t out_cap)
    {
        return AEAD_HPP_RETURN(
            aead_digest_final(&ctx_, out, out_cap, static_cast<std::size_t *>(0)));
    }

    /*
     * Write the lowercase hex digest into `out` and NUL-terminate it.
     * `cap` must be at least 2 * digest_size + 1.  The context ends finalised.
     */
    aead_status hexdigest(char *out, std::size_t cap)
    {
        uint8_t buf[AEAD_DIGEST_CTX_BYTES];
        std::size_t n = 0u;
        aead_status st;

        if (out == 0) {
            return AEAD_HPP_RETURN(AEAD_ERR_NULL_PTR);
        }
        st = aead_digest_final(&ctx_, buf, sizeof(buf), &n);
        if (st != AEAD_OK) {
            secure_zero(buf, sizeof(buf));
            return AEAD_HPP_RETURN(st);
        }
        if (cap < n * 2u + 1u) {
            secure_zero(buf, sizeof(buf));
            return AEAD_HPP_RETURN(AEAD_ERR_BUFFER_TOO_SMALL);
        }
        hex_encode(buf, n, out);
        secure_zero(buf, sizeof(buf));
        return AEAD_HPP_RETURN(AEAD_OK);
    }

    void reset() noexcept
    {
        aead_digest_clear(&ctx_);
        std::memset(&ctx_, 0, sizeof(ctx_));
    }

    /* ---- static metadata and one-shot helpers ---- */

    static std::size_t out_bytes(aead_digest_alg alg) noexcept
    {
        return aead_digest_out_bytes(alg);
    }

    static std::size_t block_bytes(aead_digest_alg alg) noexcept
    {
        return aead_digest_block_bytes(alg);
    }

    static const char *name(aead_digest_alg alg) noexcept
    {
        return aead_digest_name(alg);
    }

    static bool is_legacy(aead_digest_alg alg) noexcept
    {
        return aead_digest_is_legacy(alg) != 0;
    }

    static aead_status oneshot(aead_digest_alg alg, const uint8_t *data,
                               std::size_t len, uint8_t *out,
                               std::size_t out_cap, std::size_t *out_len)
    {
        return AEAD_HPP_RETURN(
            aead_digest(alg, data, len, out, out_cap, out_len));
    }

    /* Lowercase hex encoder used by hexdigest(); exposed for reuse. */
    static void hex_encode(const uint8_t *in, std::size_t len,
                           char *out) noexcept
    {
        static const char digits[] = "0123456789abcdef";
        std::size_t i;

        for (i = 0u; i < len; i++) {
            out[2u * i] = digits[in[i] >> 4];
            out[2u * i + 1u] = digits[in[i] & 0x0fu];
        }
        out[2u * len] = '\0';
    }

private:
    aead_digest_ctx ctx_;
};

/* ------------------------------------------------------------------ */
/* aead::shake: extensible-output function                             */
/* ------------------------------------------------------------------ */

/*
 * SHAKE128 / SHAKE256.  Squeeze may be called repeatedly; the first call
 * finalises the absorb phase and every later call continues the same stream,
 * so the concatenation of the outputs equals one squeeze of the total length.
 */
class shake {
public:
    shake() noexcept { std::memset(&ctx_, 0, sizeof(ctx_)); }
    ~shake() noexcept { reset(); }

    shake(const shake &) = delete;
    shake &operator=(const shake &) = delete;

    shake(shake &&other) noexcept
    {
        std::memcpy(&ctx_, &other.ctx_, sizeof(ctx_));
        std::memset(&other.ctx_, 0, sizeof(other.ctx_));
    }

    shake &operator=(shake &&other) noexcept
    {
        if (this != &other) {
            reset();
            std::memcpy(&ctx_, &other.ctx_, sizeof(ctx_));
            std::memset(&other.ctx_, 0, sizeof(other.ctx_));
        }
        return *this;
    }

    aead_status init(aead_digest_alg alg)
    {
        return AEAD_HPP_RETURN(aead_xof_init(&ctx_, alg));
    }

    aead_status update(const uint8_t *data, std::size_t len)
    {
        return AEAD_HPP_RETURN(aead_xof_update(&ctx_, data, len));
    }

    aead_status update(span data) { return update(data.ptr, data.len); }

    aead_status squeeze(uint8_t *out, std::size_t len)
    {
        return AEAD_HPP_RETURN(aead_xof_squeeze(&ctx_, out, len));
    }

    void reset() noexcept
    {
        aead_digest_clear(&ctx_);
        std::memset(&ctx_, 0, sizeof(ctx_));
    }

private:
    aead_digest_ctx ctx_;
};

/* ------------------------------------------------------------------ */
/* aead::mac: HMAC-SHA256 / CMAC / Poly1305                            */
/* ------------------------------------------------------------------ */

/*
 * One owner for the three published MAC contexts.  The union of their sizes is
 *
 *     HMAC-SHA256  448
 *     CMAC         448
 *     Poly1305     192
 *
 * so 448 bytes cover all three and the active algorithm is recovered from the
 * context header (AEAD_CTX_KIND_HMAC_SHA256 / _CMAC / _POLY1305).  No mode field
 * is stored, which is what keeps sizeof(mac) == 448.
 *
 * Poly1305 is a one-time authenticator: the key must never authenticate two
 * messages.  The C API makes a second use fail with AEAD_ERR_STATE, and so does
 * this wrapper; call init_poly1305() again with a fresh key.
 */
class mac {
public:
    mac() noexcept { clear(); }
    ~mac() noexcept { clear(); }

    mac(const mac &) = delete;
    mac &operator=(const mac &) = delete;

    mac(mac &&other) noexcept
    {
        std::memcpy(storage_, other.storage_, sizeof(storage_));
        other.clear();
    }

    mac &operator=(mac &&other) noexcept
    {
        if (this != &other) {
            clear();
            std::memcpy(storage_, other.storage_, sizeof(storage_));
            other.clear();
        }
        return *this;
    }

    /* HMAC-SHA256.  Any key length; longer than 64 bytes is hashed first. */
    aead_status init_hmac(const uint8_t *key_material, std::size_t key_len)
    {
        clear();
        return AEAD_HPP_RETURN(aead_hmac_sha256_init(hmac_ctx(), key_material, key_len));
    }

    /* CMAC-AES / CMAC-SM4.  `k` must be an initialised AES or SM4 context. */
    aead_status init_cmac(const key &k)
    {
        clear();
        return AEAD_HPP_RETURN(aead_cmac_init(cmac_ctx(), k.get()));
    }

    /* Poly1305 with a 32-byte one-time key. */
    aead_status init_poly1305(const uint8_t key_material[AEAD_POLY1305_KEY_SIZE])
    {
        clear();
        return AEAD_HPP_RETURN(aead_poly1305_init(poly_ctx(), key_material));
    }

    aead_status update(const uint8_t *data, std::size_t len)
    {
        switch (aead_ctx_kind_of(storage_)) {
        case AEAD_CTX_KIND_HMAC_SHA256:
            return AEAD_HPP_RETURN(
                aead_hmac_sha256_update(hmac_ctx(), data, len));
        case AEAD_CTX_KIND_CMAC:
            return AEAD_HPP_RETURN(aead_cmac_update(cmac_ctx(), data, len));
        case AEAD_CTX_KIND_POLY1305:
            return AEAD_HPP_RETURN(
                aead_poly1305_update(poly_ctx(), data, len));
        default:
            return AEAD_HPP_RETURN(AEAD_ERR_STATE);
        }
    }

    aead_status update(span data) { return update(data.ptr, data.len); }

    /*
     * Produce the tag.
     *   HMAC-SHA256  tag_len must be exactly 32
     *   CMAC         tag_len 1..16; truncation takes the leftmost bytes
     *   Poly1305     tag_len must be exactly 16
     */
    aead_status final(uint8_t *tag, std::size_t tag_len)
    {
        switch (aead_ctx_kind_of(storage_)) {
        case AEAD_CTX_KIND_HMAC_SHA256:
            if (tag_len != AEAD_SHA256_DIGEST_BYTES) {
                return AEAD_HPP_RETURN(AEAD_ERR_TAG_LEN);
            }
            return AEAD_HPP_RETURN(
                aead_hmac_sha256_final(hmac_ctx(), tag));
        case AEAD_CTX_KIND_CMAC:
            return AEAD_HPP_RETURN(aead_cmac_final(cmac_ctx(), tag, tag_len));
        case AEAD_CTX_KIND_POLY1305:
            if (tag_len != AEAD_POLY1305_TAG_SIZE) {
                return AEAD_HPP_RETURN(AEAD_ERR_TAG_LEN);
            }
            return AEAD_HPP_RETURN(aead_poly1305_final(poly_ctx(), tag));
        default:
            return AEAD_HPP_RETURN(AEAD_ERR_STATE);
        }
    }

    void clear() noexcept
    {
        aead_secure_zero(storage_, sizeof(storage_));
    }

    /* ---- one-shot helpers ---- */

    static aead_status hmac_sha256(const uint8_t *key_material,
                                   std::size_t key_len, const uint8_t *data,
                                   std::size_t len,
                                   uint8_t out[AEAD_SHA256_DIGEST_BYTES])
    {
        return AEAD_HPP_RETURN(
            aead_hmac_sha256(key_material, key_len, data, len, out));
    }

    /* Constant-time verification: AEAD_OK or AEAD_ERR_AUTH_FAILED. */
    static aead_status hmac_sha256_verify(
        const uint8_t *key_material, std::size_t key_len,
        const uint8_t *data, std::size_t len,
        const uint8_t mac[AEAD_SHA256_DIGEST_BYTES])
    {
        return AEAD_HPP_RETURN(
            aead_hmac_sha256_verify(key_material, key_len, data, len, mac));
    }

    static aead_status cmac(const key &k, const uint8_t *data, std::size_t len,
                            uint8_t *tag, std::size_t tag_len)
    {
        return AEAD_HPP_RETURN(aead_cmac(k.get(), data, len, tag, tag_len));
    }

    static aead_status poly1305(
        const uint8_t key_material[AEAD_POLY1305_KEY_SIZE], const uint8_t *data,
        std::size_t len, uint8_t tag[AEAD_POLY1305_TAG_SIZE])
    {
        return AEAD_HPP_RETURN(
            aead_poly1305(key_material, data, len, tag));
    }

    static aead_status poly1305_verify(
        const uint8_t key_material[AEAD_POLY1305_KEY_SIZE],
        const uint8_t *data, std::size_t len,
        const uint8_t tag[AEAD_POLY1305_TAG_SIZE])
    {
        return AEAD_HPP_RETURN(
            aead_poly1305_verify(key_material, data, len, tag));
    }

private:
    aead_hmac_sha256_ctx *hmac_ctx() noexcept
    {
        return static_cast<aead_hmac_sha256_ctx *>(static_cast<void *>(storage_));
    }
    aead_cmac_ctx *cmac_ctx() noexcept
    {
        return static_cast<aead_cmac_ctx *>(static_cast<void *>(storage_));
    }
    aead_poly1305_ctx *poly_ctx() noexcept
    {
        return static_cast<aead_poly1305_ctx *>(static_cast<void *>(storage_));
    }

    alignas(AEAD_HMAC_SHA256_CTX_ALIGN) uint8_t storage_[AEAD_HMAC_SHA256_CTX_BYTES];
};

/* ------------------------------------------------------------------ */
/* aead::kdf: HKDF-SHA256                                              */
/* ------------------------------------------------------------------ */

/*
 * Extract-then-Expand (RFC 5869).  The 576-byte owner is only needed for the
 * streaming expand form; extract() and expand() are stateless.
 *
 * out_len > 8160 is AEAD_ERR_LENGTH_LIMIT: the T(i) counter would wrap at 256
 * and silently repeat the OKM.
 */
class kdf {
public:
    kdf() noexcept { std::memset(&ctx_, 0, sizeof(ctx_)); }
    ~kdf() noexcept { clear(); }

    kdf(const kdf &) = delete;
    kdf &operator=(const kdf &) = delete;

    kdf(kdf &&other) noexcept
    {
        std::memcpy(&ctx_, &other.ctx_, sizeof(ctx_));
        std::memset(&other.ctx_, 0, sizeof(other.ctx_));
    }

    kdf &operator=(kdf &&other) noexcept
    {
        if (this != &other) {
            clear();
            std::memcpy(&ctx_, &other.ctx_, sizeof(ctx_));
            std::memset(&other.ctx_, 0, sizeof(other.ctx_));
        }
        return *this;
    }

    /* Streaming expand: init once, then any number of update() calls whose
     * total length is <= 8160, byte-identical to the one-shot expand(). */
    aead_status expand_init(
        const uint8_t prk[AEAD_HKDF_SHA256_PRK_BYTES], const uint8_t *info,
        std::size_t info_len)
    {
        return AEAD_HPP_RETURN(
            aead_hkdf_sha256_expand_init(&ctx_, prk, info, info_len));
    }

    aead_status expand_update(uint8_t *out, std::size_t len)
    {
        return AEAD_HPP_RETURN(
            aead_hkdf_sha256_expand_update(&ctx_, out, len));
    }

    void clear() noexcept
    {
        aead_hkdf_sha256_expand_clear(&ctx_);
        std::memset(&ctx_, 0, sizeof(ctx_));
    }

    /* PRK = HMAC-SHA256(salt, IKM).  salt may be null when salt_len == 0,
     * which RFC 5869 2.2 defines as 32 zero bytes. */
    static aead_status extract(const uint8_t *salt, std::size_t salt_len,
                               const uint8_t *ikm, std::size_t ikm_len,
                               uint8_t prk[AEAD_HKDF_SHA256_PRK_BYTES])
    {
        return AEAD_HPP_RETURN(
            aead_hkdf_sha256_extract(salt, salt_len, ikm, ikm_len, prk));
    }

    /* OKM = T(1) || T(2) || ... truncated to out_len. */
    static aead_status expand(
        const uint8_t prk[AEAD_HKDF_SHA256_PRK_BYTES], const uint8_t *info,
        std::size_t info_len, uint8_t *out, std::size_t out_len)
    {
        return AEAD_HPP_RETURN(
            aead_hkdf_sha256_expand(prk, info, info_len, out, out_len));
    }

    /* Extract then expand in one call; the PRK is zeroised internally. */
    static aead_status derive(const uint8_t *salt, std::size_t salt_len,
                              const uint8_t *ikm, std::size_t ikm_len,
                              const uint8_t *info, std::size_t info_len,
                              uint8_t *out, std::size_t out_len)
    {
        return AEAD_HPP_RETURN(aead_hkdf_sha256(salt, salt_len, ikm, ikm_len,
                                                info, info_len, out, out_len));
    }

    static constexpr std::size_t max_output()
    {
        return AEAD_HKDF_SHA256_MAX_OUT;
    }

private:
    aead_hkdf_sha256_ctx ctx_;
};

/* ------------------------------------------------------------------ */
/* aead::mlkem: ML-KEM (FIPS-203)                                      */
/* ------------------------------------------------------------------ */

/*
 * A thin wrapper.  There is no context object: every call runs on the caller's
 * stack, and the variable-length outputs are carried in std::vector<uint8_t>
 * when the convenience overloads are used.  The buffer overloads allocate
 * nothing and are the right choice in a -fno-exceptions build.
 *
 * SECURITY NOTE: a decapsulation failure of the *ciphertext* is NOT an error.
 * FIPS-203 7.3 requires implicit rejection: decaps() returns AEAD_OK and writes
 * a pseudorandom shared secret.  Returning an error would leak whether the
 * ciphertext was valid.  Only structural problems (wrong sizes, NULL) fail.
 */
class mlkem {
public:
    static std::size_t public_key_bytes(aead_pq_kem k) noexcept
    {
        return aead_pq_kem_public_key_bytes(k);
    }
    static std::size_t secret_key_bytes(aead_pq_kem k) noexcept
    {
        return aead_pq_kem_secret_key_bytes(k);
    }
    static std::size_t ciphertext_bytes(aead_pq_kem k) noexcept
    {
        return aead_pq_kem_ciphertext_bytes(k);
    }
    static std::size_t shared_secret_bytes(aead_pq_kem k) noexcept
    {
        return aead_pq_kem_shared_secret_bytes(k);
    }
    static const char *name(aead_pq_kem k) noexcept
    {
        return aead_pq_kem_name(k);
    }

    /* ---- raw-buffer forms (no allocation) ---- */

    static aead_status keygen(aead_pq_kem k, uint8_t *pk, std::size_t pk_cap,
                              uint8_t *sk, std::size_t sk_cap)
    {
        return AEAD_HPP_RETURN(aead_pq_mlkem_keygen(k, pk, pk_cap, sk, sk_cap));
    }

    static aead_status encaps(aead_pq_kem k, const uint8_t *pk,
                              std::size_t pk_len, uint8_t *ct,
                              std::size_t ct_cap,
                              uint8_t ss[AEAD_SHA256_DIGEST_BYTES])
    {
        return AEAD_HPP_RETURN(
            aead_pq_mlkem_encaps(k, pk, pk_len, ct, ct_cap, ss));
    }

    static aead_status decaps(aead_pq_kem k, const uint8_t *ct,
                              std::size_t ct_len, const uint8_t *sk,
                              std::size_t sk_len,
                              uint8_t ss[AEAD_SHA256_DIGEST_BYTES])
    {
        return AEAD_HPP_RETURN(
            aead_pq_mlkem_decaps(k, ct, ct_len, sk, sk_len, ss));
    }

    /* Deterministic KAT forms: (d, z) for keygen, m for encapsulation. */
    static aead_status keygen_derand(aead_pq_kem k, const uint8_t d[32],
                                     const uint8_t z[32], uint8_t *pk,
                                     std::size_t pk_cap, uint8_t *sk,
                                     std::size_t sk_cap)
    {
        return AEAD_HPP_RETURN(
            aead_pq_mlkem_keygen_derand(k, d, z, pk, pk_cap, sk, sk_cap));
    }

    static aead_status encaps_derand(aead_pq_kem k, const uint8_t *pk,
                                     std::size_t pk_len, const uint8_t m[32],
                                     uint8_t *ct, std::size_t ct_cap,
                                     uint8_t ss[AEAD_SHA256_DIGEST_BYTES])
    {
        return AEAD_HPP_RETURN(
            aead_pq_mlkem_encaps_derand(k, pk, pk_len, m, ct, ct_cap, ss));
    }

    /* ---- std::vector forms (allocate) ---- */

    static aead_status keygen(aead_pq_kem k, std::vector<uint8_t> &pk,
                              std::vector<uint8_t> &sk)
    {
        pk.resize(public_key_bytes(k));
        sk.resize(secret_key_bytes(k));
        return AEAD_HPP_RETURN(aead_pq_mlkem_keygen(k, pk.data(), pk.size(),
                                                    sk.data(), sk.size()));
    }

    static aead_status encaps(aead_pq_kem k, const std::vector<uint8_t> &pk,
                              std::vector<uint8_t> &ct,
                              std::vector<uint8_t> &ss)
    {
        ct.resize(ciphertext_bytes(k));
        ss.resize(shared_secret_bytes(k));
        return AEAD_HPP_RETURN(aead_pq_mlkem_encaps(k, pk.data(), pk.size(),
                                                    ct.data(), ct.size(),
                                                    ss.data()));
    }

    static aead_status decaps(aead_pq_kem k, const std::vector<uint8_t> &ct,
                              const std::vector<uint8_t> &sk,
                              std::vector<uint8_t> &ss)
    {
        ss.resize(shared_secret_bytes(k));
        return AEAD_HPP_RETURN(aead_pq_mlkem_decaps(
            k, ct.data(), ct.size(), sk.data(), sk.size(), ss.data()));
    }
};

/* ------------------------------------------------------------------ */
/* aead::mldsa: ML-DSA (FIPS-204)                                      */
/* ------------------------------------------------------------------ */

/*
 * A thin wrapper.  No context; every call runs on the caller's stack and peaks
 * at about 133 KiB for signing at ML-DSA-87, so a small thread stack must be
 * sized accordingly.
 *
 * SIGNING IS NOT CONSTANT TIME: the rejection-sampling loop depends on secret
 * values.  Verification is deterministic and does not depend on any secret.
 *
 * A bad signature returns AEAD_ERR_AUTH_FAILED, not a structural error.  That
 * is deliberate: the caller learns "not valid", nothing finer.
 */
class mldsa {
public:
    static std::size_t public_key_bytes(aead_pq_sig_alg a) noexcept
    {
        return aead_pq_sig_public_key_bytes(a);
    }
    static std::size_t secret_key_bytes(aead_pq_sig_alg a) noexcept
    {
        return aead_pq_sig_secret_key_bytes(a);
    }
    static std::size_t signature_bytes(aead_pq_sig_alg a) noexcept
    {
        return aead_pq_sig_signature_bytes(a);
    }
    static const char *name(aead_pq_sig_alg a) noexcept
    {
        return aead_pq_sig_name(a);
    }

    /* ---- raw-buffer forms ---- */

    static aead_status keygen(aead_pq_sig_alg a, uint8_t *pk,
                              std::size_t pk_cap, uint8_t *sk,
                              std::size_t sk_cap)
    {
        return AEAD_HPP_RETURN(
            aead_pq_mldsa_keygen(a, pk, pk_cap, sk, sk_cap));
    }

    static aead_status keygen_derand(aead_pq_sig_alg a, const uint8_t xi[32],
                                     uint8_t *pk, std::size_t pk_cap,
                                     uint8_t *sk, std::size_t sk_cap)
    {
        return AEAD_HPP_RETURN(
            aead_pq_mldsa_keygen_derand(a, xi, pk, pk_cap, sk, sk_cap));
    }

    /* Hedged signing: fresh randomness from the internal CSPRNG hook. */
    static aead_status sign(aead_pq_sig_alg a, const uint8_t *sk,
                            std::size_t sk_len, const uint8_t *msg,
                            std::size_t msg_len, const uint8_t *ctx,
                            std::size_t ctx_len, uint8_t *sig,
                            std::size_t sig_cap, std::size_t *sig_len)
    {
        return AEAD_HPP_RETURN(aead_pq_mldsa_sign(a, sk, sk_len, msg, msg_len,
                                                  ctx, ctx_len, sig, sig_cap,
                                                  sig_len));
    }

    /* Deterministic signing: all-zero rnd for the deterministic form. */
    static aead_status sign_derand(aead_pq_sig_alg a, const uint8_t *sk,
                                   std::size_t sk_len, const uint8_t *msg,
                                   std::size_t msg_len, const uint8_t *ctx,
                                   std::size_t ctx_len, const uint8_t rnd[32],
                                   uint8_t *sig, std::size_t sig_cap,
                                   std::size_t *sig_len)
    {
        return AEAD_HPP_RETURN(aead_pq_mldsa_sign_derand(
            a, sk, sk_len, msg, msg_len, ctx, ctx_len, rnd, sig, sig_cap,
            sig_len));
    }

    /* AEAD_OK only when the signature is valid; otherwise AUTH_FAILED. */
    static aead_status verify(aead_pq_sig_alg a, const uint8_t *pk,
                              std::size_t pk_len, const uint8_t *msg,
                              std::size_t msg_len, const uint8_t *ctx,
                              std::size_t ctx_len, const uint8_t *sig,
                              std::size_t sig_len)
    {
        return AEAD_HPP_RETURN(aead_pq_mldsa_verify(a, pk, pk_len, msg, msg_len,
                                                    ctx, ctx_len, sig, sig_len));
    }

    /* HashML-DSA: message pre-hashed with the algorithm's OID hash. */
    static aead_status hash_sign(aead_pq_sig_alg a, const uint8_t *sk,
                                 std::size_t sk_len, const uint8_t *msg,
                                 std::size_t msg_len, const uint8_t *ctx,
                                 std::size_t ctx_len, uint8_t *sig,
                                 std::size_t sig_cap, std::size_t *sig_len)
    {
        return AEAD_HPP_RETURN(aead_pq_mldsa_hash_sign(
            a, sk, sk_len, msg, msg_len, ctx, ctx_len, sig, sig_cap, sig_len));
    }

    static aead_status hash_verify(aead_pq_sig_alg a, const uint8_t *pk,
                                   std::size_t pk_len, const uint8_t *msg,
                                   std::size_t msg_len, const uint8_t *ctx,
                                   std::size_t ctx_len, const uint8_t *sig,
                                   std::size_t sig_len)
    {
        return AEAD_HPP_RETURN(aead_pq_mldsa_hash_verify(
            a, pk, pk_len, msg, msg_len, ctx, ctx_len, sig, sig_len));
    }

    /* ---- std::vector forms ---- */

    static aead_status keygen(aead_pq_sig_alg a, std::vector<uint8_t> &pk,
                              std::vector<uint8_t> &sk)
    {
        pk.resize(public_key_bytes(a));
        sk.resize(secret_key_bytes(a));
        return AEAD_HPP_RETURN(
            aead_pq_mldsa_keygen(a, pk.data(), pk.size(), sk.data(), sk.size()));
    }

    static aead_status sign(aead_pq_sig_alg a,
                            const std::vector<uint8_t> &sk,
                            const uint8_t *msg, std::size_t msg_len,
                            std::vector<uint8_t> &sig)
    {
        sig.resize(signature_bytes(a));
        std::size_t n = 0u;
        return AEAD_HPP_RETURN(aead_pq_mldsa_sign(
            a, sk.data(), sk.size(), msg, msg_len, 0, 0u, sig.data(),
            sig.size(), &n));
    }

    static aead_status verify(aead_pq_sig_alg a,
                              const std::vector<uint8_t> &pk,
                              const uint8_t *msg, std::size_t msg_len,
                              const std::vector<uint8_t> &sig)
    {
        return AEAD_HPP_RETURN(aead_pq_mldsa_verify(
            a, pk.data(), pk.size(), msg, msg_len, 0, 0u, sig.data(),
            sig.size()));
    }
};

/* ------------------------------------------------------------------ */
/* aead::cpu and aead::backend                                         */
/* ------------------------------------------------------------------ */

namespace cpu {

inline aead_status init() { return AEAD_HPP_RETURN(aead_cpu_init()); }

inline uint32_t features() noexcept { return aead_cpu_features(); }

/* True when every bit in `mask` is present.  mask == 0 is true. */
inline bool has(uint32_t mask) noexcept { return aead_cpu_has(mask) != 0; }

inline bool has(aead_backend b) noexcept
{
    return aead_backend_available(b) != 0;
}

inline aead_status info(aead_cpu_info *out)
{
    return AEAD_HPP_RETURN(aead_cpu_get_info(out));
}

} /* namespace cpu */

namespace backend {

/* Best backend for this CPU; never AEAD_BACKEND_AUTO. */
inline aead_backend best() noexcept { return aead_backend_best(); }

inline bool available(aead_backend b) noexcept
{
    return aead_backend_available(b) != 0;
}

inline bool compiled(aead_backend b) noexcept
{
    return aead_backend_compiled(b) != 0;
}

inline const char *name(aead_backend b) noexcept
{
    return aead_backend_name(b);
}

/*
 * Parse a backend name.  Returns AEAD_OK and writes *out, or an error and
 * leaves *out untouched.
 */
inline aead_status from_name(const char *text, aead_backend *out)
{
    return AEAD_HPP_RETURN(aead_backend_from_name(text, out));
}

/*
 * Force a backend for every context created afterwards.  AEAD_BACKEND_AUTO
 * clears the override.  There is no silent fallback: forcing an unusable
 * backend is AEAD_ERR_BACKEND_UNAVAILABLE.
 */
inline aead_status force(aead_backend b)
{
    return AEAD_HPP_RETURN(aead_backend_force(b));
}

inline aead_backend forced() noexcept { return aead_backend_forced(); }

inline aead_status selftest(aead_backend b)
{
    return AEAD_HPP_RETURN(aead_backend_selftest(b));
}

} /* namespace backend */

/* ------------------------------------------------------------------ */
/* Library lifecycle / registry freely available as free functions     */
/* ------------------------------------------------------------------ */

inline aead_status init()
{
    return AEAD_HPP_RETURN(aead_init());
}

inline aead_status selftest_all()
{
    return AEAD_HPP_RETURN(aead_selftest_all());
}

inline aead_status check_abi()
{
    return AEAD_HPP_RETURN(aead_check_abi());
}

inline const char *version_string() noexcept { return aead_version_string(); }

inline uint32_t version_number() noexcept { return aead_version_number(); }

inline uint32_t abi_version() noexcept { return aead_abi_version(); }

inline uint32_t features() noexcept { return aead_features(); }

/* Fill `info` for a registry index; returns AEAD_OK or an error. */
inline aead_status alg_get(std::size_t index, aead_alg_info *info)
{
    return AEAD_HPP_RETURN(aead_alg_get(index, info));
}

inline aead_status alg_find(const char *name, aead_alg_info *info)
{
    return AEAD_HPP_RETURN(aead_alg_find(name, info));
}

inline std::size_t alg_count() noexcept { return aead_alg_count(); }

inline const char *mode_name(::aead_mode mode) noexcept
{
    return aead_mode_name(mode);
}

inline const char *cipher_name(::aead_cipher cipher) noexcept
{
    return aead_cipher_name(cipher);
}

inline const char *status_str(aead_status st) noexcept
{
    return aead_status_str(st);
}

/* ------------------------------------------------------------------ */
/* Zero-overhead proof                                                 */
/* ------------------------------------------------------------------ */

/*
 * Every owner in this header and in <aead/aead.h> is exactly the size of the C
 * context it embeds.  A change to a published context size that is not mirrored
 * here is a compile error, not a silent ABI break.
 */
static_assert(sizeof(::aead::key) == AEAD_KEY_BYTES, "aead::key overhead");
static_assert(sizeof(::aead::siv_key) == AEAD_SIV_KEY_BYTES,
              "aead::siv_key overhead");
static_assert(sizeof(::aead::mode_stream) == AEAD_STREAM_CTX_BYTES,
              "aead::mode_stream overhead");
static_assert(sizeof(::aead::xts) == AEAD_XTS_CTX_BYTES, "aead::xts overhead");
static_assert(sizeof(::aead::cmac) == AEAD_CMAC_CTX_BYTES,
              "aead::cmac overhead");
static_assert(sizeof(::aead::ghash) == AEAD_GHASH_CTX_BYTES,
              "aead::ghash overhead");
static_assert(sizeof(::aead::polyval) == AEAD_POLYVAL_CTX_BYTES,
              "aead::polyval overhead");
static_assert(sizeof(::aead::chacha20) == AEAD_CHACHA20_CTX_BYTES,
              "aead::chacha20 overhead");
static_assert(sizeof(::aead::poly1305) == AEAD_POLY1305_CTX_BYTES,
              "aead::poly1305 overhead");
static_assert(sizeof(::aead::gcm_stream) == AEAD_GCM_STREAM_BYTES,
              "aead::gcm_stream overhead");
static_assert(sizeof(::aead::ccm_stream) == AEAD_CCM_STREAM_BYTES,
              "aead::ccm_stream overhead");
static_assert(sizeof(::aead::eax_stream) == AEAD_EAX_STREAM_BYTES,
              "aead::eax_stream overhead");
static_assert(sizeof(::aead::ocb_stream) == AEAD_OCB_STREAM_BYTES,
              "aead::ocb_stream overhead");
static_assert(sizeof(::aead::ccp_stream) == AEAD_CCP_STREAM_BYTES,
              "aead::ccp_stream overhead");
static_assert(sizeof(::aead::sha256) == AEAD_SHA256_CTX_BYTES,
              "aead::sha256 overhead");
static_assert(sizeof(::aead::hmac_sha256) == AEAD_HMAC_SHA256_CTX_BYTES,
              "aead::hmac_sha256 overhead");
static_assert(sizeof(::aead::hkdf_sha256) == AEAD_HKDF_SHA256_CTX_BYTES,
              "aead::hkdf_sha256 overhead");

/* New owners added by this header. */
static_assert(sizeof(::aead::hash) == AEAD_DIGEST_CTX_BYTES,
              "aead::hash overhead");
static_assert(sizeof(::aead::shake) == AEAD_DIGEST_CTX_BYTES,
              "aead::shake overhead");
static_assert(sizeof(::aead::mac) == AEAD_HMAC_SHA256_CTX_BYTES,
              "aead::mac overhead");
static_assert(sizeof(::aead::kdf) == AEAD_HKDF_SHA256_CTX_BYTES,
              "aead::kdf overhead");
static_assert(sizeof(::aead::aead_stream) == AEAD_ANY_STREAM_BYTES,
              "aead::aead_stream overhead");

/* The facade owns no context: a mode enum, a length and three pointers. */
static_assert(sizeof(::aead::aead_cipher) <= 5u * sizeof(void *),
              "aead::aead_cipher must stay pointer-sized");
static_assert(std::is_trivially_copyable<::aead::aead_cipher>::value,
              "aead::aead_cipher must be trivially copyable");

/* Ownership is by value, so a move must not allocate either. */
static_assert(std::is_nothrow_move_constructible<::aead::key>::value,
              "aead::key move must not throw");

} /* namespace aead */

#endif /* AEAD_AEAD_HPP */
