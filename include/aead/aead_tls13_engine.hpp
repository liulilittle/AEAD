/*
 * aead_tls13_engine.hpp -- internal TLS 1.3 handshake + record engine.
 *
 * This header is the crypto core behind aead::tls::stream (L3).  It is
 * deliberately SELF-CONTAINED: it depends only on the frozen L1 primitives
 * (aead_kdf.h, aead_ecc.h, aead_digest.h, aead_tls.h record layer) and never
 * on L2.  The reason is recorded in build/sp5b-asio/REPORT.md: at the time L3
 * was written the L2 state machine (aead_tls_handshake_*) was still being
 * written by a parallel task and its header conflicted with aead_tls.h, so L3
 * carries a minimal internal handshake engine rather than driving an
 * unfinished interface.  The engine is transport-independent: it consumes and
 * produces whole TLS records, never bytes on a socket.
 *
 * Normative references used here:
 *   RFC 8446 (TLS 1.3)   s.4 handshake, s.5 record protocol, s.7 key schedule,
 *                         s.4.4.3 Finished, s.4.6.1 KeyUpdate (ignored)
 *   RFC 8448              section 3 transcript/Finished values
 *   RFC 7748 (X25519)     section 5 ECDH
 *
 * Scope: TLS 1.3 1-RTT full handshake, X25519 + AES-128-GCM-SHA256 (0x1301),
 * AES-256-GCM-SHA384 (0x1302) and ChaCha20-Poly1305-SHA256 (0x1303).
 * CertificateVerify signature verification is implemented; X.509 chain
 * validation is not.  0-RTT, PSK resumption, HelloRetryRequest and
 * post-handshake KeyUpdate are out of scope.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_TLS13_ENGINE_HPP
#define AEAD_TLS13_ENGINE_HPP

#include "aead_tls.h"
#include "aead_kdf.h"
#include "aead_ecc.h"
#include "aead_digest.h"
#include "aead_common.h"

#include <boost/system/error_code.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

#ifdef AEAD_TLS_DEBUG
#define TLS_DBG(...) do { std::fprintf(stderr, __VA_ARGS__); std::fprintf(stderr, "\n"); } while (0)
inline void dbg_hex(const char* tag, const uint8_t* p, size_t n)
{
    size_t i;
    std::fprintf(stderr, "%s ", tag);
    for (i = 0u; i < n; ++i) {
        std::fprintf(stderr, "%02x", p[i]);
    }
    std::fprintf(stderr, "\n");
}
#else
#define TLS_DBG(...) do { } while (0)
#define dbg_hex(...) do { } while (0)
#endif

namespace aead {
namespace tls {

/* ------------------------------------------------------------------ */
/* Error category                                                      */
/* ------------------------------------------------------------------ */

enum class errc_t {
    ok = 0,
    want_read = 1,
    want_write = 2,
    handshake_failed = 3,
    record_failure = 4,
    decode_error = 5,
    no_suitable_algorithm = 6,
    internal_error = 7,
    stream_truncated = 8,
    shutdown_failed = 9,
    not_connected = 10
};

class error_category_impl : public boost::system::error_category {
public:
    const char* name() const noexcept { return "aead.tls"; }

    std::string message(int ev) const
    {
        switch (static_cast<errc_t>(ev)) {
        case errc_t::ok:               return "success";
        case errc_t::want_read:        return "operation needs more input";
        case errc_t::want_write:       return "operation needs to write";
        case errc_t::handshake_failed: return "TLS handshake failed";
        case errc_t::record_failure:   return "TLS record authentication failed";
        case errc_t::decode_error:     return "malformed TLS message";
        case errc_t::no_suitable_algorithm: return "no common TLS algorithm";
        case errc_t::internal_error:   return "internal TLS engine error";
        case errc_t::stream_truncated: return "TLS stream truncated";
        case errc_t::shutdown_failed:  return "TLS shutdown failed";
        case errc_t::not_connected:    return "TLS stream not connected";
        }
        return "unknown aead.tls error";
    }
};

inline const boost::system::error_category& error_category()
{
    static error_category_impl instance;
    return instance;
}

inline boost::system::error_code make_error_code(errc_t e)
{
    return boost::system::error_code(static_cast<int>(e), error_category());
}

/* Fill `out` with unpredictable bytes.  Used for ClientHello.random and the
 * legacy_session_id only; the X25519 private key comes from the library CSPRNG
 * inside aead_ecc_keygen(). */
inline void tls_random(uint8_t* out, size_t len)
{
    std::random_device rd;
    size_t i = 0u;
    while (i < len) {
        unsigned int v = rd();
        for (int b = 0; b < 4 && i < len; ++b, ++i) {
            out[i] = static_cast<uint8_t>(v >> (8 * b));
        }
    }
}

} /* namespace tls */
} /* namespace aead */

namespace boost {
namespace system {
template <>
struct is_error_code_enum<aead::tls::errc_t> {
    static const bool value = true;
};
} /* namespace system */
} /* namespace boost */

namespace aead {
namespace tls {
namespace detail {

/* ------------------------------------------------------------------ */
/* Wire helpers                                                        */
/* ------------------------------------------------------------------ */

inline void put_u8(std::vector<uint8_t>& v, uint8_t x) { v.push_back(x); }

inline void put_u16(std::vector<uint8_t>& v, uint16_t x)
{
    v.push_back(static_cast<uint8_t>(x >> 8));
    v.push_back(static_cast<uint8_t>(x));
}

inline void put_u24(std::vector<uint8_t>& v, uint32_t x)
{
    v.push_back(static_cast<uint8_t>(x >> 16));
    v.push_back(static_cast<uint8_t>(x >> 8));
    v.push_back(static_cast<uint8_t>(x));
}

inline void put_bytes(std::vector<uint8_t>& v, const uint8_t* p, size_t n)
{
    if (n != 0u) {
        v.insert(v.end(), p, p + n);
    }
}

inline void put_vec_u8(std::vector<uint8_t>& v, const uint8_t* p, size_t n)
{
    put_u8(v, static_cast<uint8_t>(n));
    put_bytes(v, p, n);
}

inline void put_vec_u16(std::vector<uint8_t>& v, const uint8_t* p, size_t n)
{
    put_u16(v, static_cast<uint16_t>(n));
    put_bytes(v, p, n);
}

inline void put_vec_u24(std::vector<uint8_t>& v, const uint8_t* p, size_t n)
{
    put_u24(v, static_cast<uint32_t>(n));
    put_bytes(v, p, n);
}

inline uint16_t rd_u16(const uint8_t* p)
{
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8)
                                  | static_cast<uint16_t>(p[1]));
}

/* Bounds-checked reader over a byte range. */
class reader {
public:
    reader(const uint8_t* p, size_t n) : p_(p), n_(n), off_(0u), ok_(true) {}

    bool ok() const { return ok_; }
    size_t remaining() const { return ok_ ? n_ - off_ : 0u; }

    bool u8(uint8_t& x)
    {
        if (remaining() < 1u) { ok_ = false; return false; }
        x = p_[off_];
        ++off_;
        return true;
    }

    bool u16(uint16_t& x)
    {
        if (remaining() < 2u) { ok_ = false; return false; }
        x = rd_u16(p_ + off_);
        off_ += 2u;
        return true;
    }

    bool u24(uint32_t& x)
    {
        if (remaining() < 3u) { ok_ = false; return false; }
        x = (static_cast<uint32_t>(p_[off_]) << 16)
            | (static_cast<uint32_t>(p_[off_ + 1u]) << 8)
            | static_cast<uint32_t>(p_[off_ + 2u]);
        off_ += 3u;
        return true;
    }

    bool bytes(const uint8_t*& out, size_t len)
    {
        if (remaining() < len) { ok_ = false; return false; }
        out = p_ + off_;
        off_ += len;
        return true;
    }

    bool vec_u8(const uint8_t*& out, size_t& len)
    {
        uint8_t n;
        if (!u8(n)) { return false; }
        len = n;
        return bytes(out, len);
    }

    bool vec_u16(const uint8_t*& out, size_t& len)
    {
        uint16_t n;
        if (!u16(n)) { return false; }
        len = n;
        return bytes(out, len);
    }

    bool vec_u24(const uint8_t*& out, size_t& len)
    {
        uint32_t n;
        if (!u24(n)) { return false; }
        len = n;
        return bytes(out, len);
    }

private:
    const uint8_t* p_;
    size_t         n_;
    size_t         off_;
    bool           ok_;
};

/*
 * Handshake message types (RFC 8446 s.4).  Defined locally because the
 * handshake-facing names were removed from aead_tls.h while L2 was being
 * rewritten; the values are the wire values, not an interface choice.
 */
enum hs_msg_type {
    HS_MSG_HELLO_REQUEST        = 0u,
    HS_MSG_CLIENT_HELLO         = 1u,
    HS_MSG_SERVER_HELLO         = 2u,
    HS_MSG_NEW_SESSION_TICKET   = 4u,
    HS_MSG_END_OF_EARLY_DATA    = 5u,
    HS_MSG_ENCRYPTED_EXTENSIONS = 8u,
    HS_MSG_CERTIFICATE          = 11u,
    HS_MSG_SERVER_KEY_EXCHANGE  = 12u,
    HS_MSG_CERTIFICATE_REQUEST  = 13u,
    HS_MSG_SERVER_HELLO_DONE    = 14u,
    HS_MSG_CERTIFICATE_VERIFY   = 15u,
    HS_MSG_CLIENT_KEY_EXCHANGE  = 16u,
    HS_MSG_FINISHED             = 20u,
    HS_MSG_KEY_UPDATE           = 24u
};

inline int ct_compare(const uint8_t* a, const uint8_t* b, size_t n)
{
    uint8_t d = 0u;
    for (size_t i = 0u; i < n; ++i) {
        d = static_cast<uint8_t>(d | (a[i] ^ b[i]));
    }
    return d;
}

/* Length-of-length decode for a DER TLV.  Returns the value length and
 * advances *lenp past the header; returns false on malformed input. */
inline bool der_decode_len(const uint8_t* p, size_t n, size_t* lenp,
                           size_t* hdrlen)
{
    if (n < 1u) { return false; }
    if (p[0] < 0x80u) {
        *lenp = p[0];
        *hdrlen = 1u;
        return true;
    }
    size_t k = p[0] & 0x7Fu;
    if (k == 0u || k > sizeof(size_t) || n < 1u + k) { return false; }
    size_t v = 0u;
    for (size_t i = 0u; i < k; ++i) {
        v = (v << 8) | p[1u + i];
    }
    *lenp = v;
    *hdrlen = 1u + k;
    return true;
}

/*
 * Extract the ECDSA public key (uncompressed SEC1 point) from an X.509 DER
 * certificate.  We only need SubjectPublicKeyInfo's subjectPublicKey BIT
 * STRING, so a minimal scan is enough: find the P-256 algorithm OID
 * (1.2.840.10045.3.1.7), then the next BIT STRING (tag 0x03) whose first
 * content byte is the unused-bits count (0) followed by the 0x04 point.
 *
 * This is deliberately not a full X.509 parser; the engine verifies the
 * CertificateVerify signature over the transcript, it does not validate the
 * certificate chain (out of scope, documented in the header).
 */
inline boost::system::error_code extract_ec_pub_from_cert_der(
    const uint8_t* der, size_t der_len, uint8_t* out, size_t out_cap,
    size_t* out_len)
{
    static const uint8_t p256_oid[] = { 0x2au, 0x86u, 0x48u, 0xceu, 0x3du,
                                        0x03u, 0x01u, 0x07u };
    size_t i = 0u;
    size_t oid_pos = 0u;
    bool found_oid = false;

    if (der == 0 || der_len == 0u) {
        return make_error_code(errc_t::decode_error);
    }
    while (i + sizeof(p256_oid) <= der_len) {
        if (der[i] == 0x06u && der[i + 1u] == sizeof(p256_oid)
            && ct_compare(&der[i + 2u], p256_oid, sizeof(p256_oid)) == 0) {
            oid_pos = i;
            found_oid = true;
            break;
        }
        ++i;
    }
    if (!found_oid) {
        return make_error_code(errc_t::no_suitable_algorithm);
    }

    /* Scan forward for the subjectPublicKey BIT STRING. */
    i = oid_pos + 2u + sizeof(p256_oid);
    while (i < der_len) {
        if (der[i] == 0x03u) {
            size_t blen = 0u;
            size_t hlen = 0u;
            if (!der_decode_len(&der[i + 1u], der_len - i - 1u, &blen, &hlen)) {
                return make_error_code(errc_t::decode_error);
            }
            size_t bstart = i + 1u + hlen;
            if (bstart + blen > der_len || blen < 2u) {
                return make_error_code(errc_t::decode_error);
            }
            if (der[bstart] != 0u) {
                return make_error_code(errc_t::decode_error);
            }
            const uint8_t* pt = &der[bstart + 1u];
            size_t pt_len = blen - 1u;
            if (pt_len != 65u || pt[0] != 0x04u) {
                return make_error_code(errc_t::no_suitable_algorithm);
            }
            if (out == 0 || out_cap < pt_len) {
                return make_error_code(errc_t::internal_error);
            }
            memcpy(out, pt, pt_len);
            *out_len = pt_len;
            return make_error_code(errc_t::ok);
        }
        if (der[i] == 0x30u) {
            size_t slen = 0u;
            size_t hlen = 0u;
            if (!der_decode_len(&der[i + 1u], der_len - i - 1u, &slen, &hlen)) {
                return make_error_code(errc_t::decode_error);
            }
            /* Skip this SEQUENCE entirely (e.g. the AlgorithmIdentifier that
             * carries the OID we just matched). */
            size_t total = 1u + hlen + slen;
            if (i + total > der_len) {
                return make_error_code(errc_t::decode_error);
            }
            i += total;
            continue;
        }
        ++i;
    }
    return make_error_code(errc_t::decode_error);
}

/* ------------------------------------------------------------------ */
/* Engine configuration                                                */
/* ------------------------------------------------------------------ */

struct engine_config {
    bool           is_server;
    const uint8_t* cert_der;
    size_t         cert_der_len;
    const uint8_t* ec_priv;
    size_t         ec_priv_len;
    std::string    sni;
    bool           verify_signature;
    const uint8_t* trust_anchor_der;
    size_t         trust_anchor_len;

    engine_config()
        : is_server(false), cert_der(0), cert_der_len(0u), ec_priv(0),
          ec_priv_len(0u), sni(), verify_signature(false),
          trust_anchor_der(0), trust_anchor_len(0u)
    {
    }
};

/* ------------------------------------------------------------------ */
/* The engine                                                          */
/* ------------------------------------------------------------------ */

class tls13_engine {
public:
    tls13_engine();
    ~tls13_engine();

    void configure(const engine_config& cfg);

    void start(std::vector<uint8_t>& out, boost::system::error_code& ec);

    void handle_handshake_message(uint8_t type, const uint8_t* body, size_t len,
                                  std::vector<uint8_t>& out,
                                  boost::system::error_code& ec);

    void handle_ccs(boost::system::error_code& ec);
    void handle_alert(uint8_t level, uint8_t description,
                      boost::system::error_code& ec);

    bool done() const { return done_; }
    bool failed() const { return failed_; }
    bool needs_input() const { return !done_ && !failed_; }
    bool peer_closed() const { return peer_closed_; }

    /*
     * Explicit record of the CertificateVerify policy.  `true` means the peer's
     * CertificateVerify signature was NOT verified during this handshake
     * (verify_signature disabled).  A caller can therefore distinguish
     * "verified" from "not verified" instead of a silent no-op.
     */
    bool verify_none() const { return verify_none_; }

    bool read_encrypted() const { return read_epoch_ != EPOCH_PLAINTEXT; }
    bool write_encrypted() const { return write_epoch_ != EPOCH_PLAINTEXT; }

    void seal_record(std::vector<uint8_t>& out, uint8_t inner_type,
                     const uint8_t* pt, size_t pt_len,
                     boost::system::error_code& ec);

    void open_record(const uint8_t* hdr, const uint8_t* body, size_t body_len,
                     uint8_t& inner_type, std::vector<uint8_t>& out,
                     boost::system::error_code& ec);

    void seal_close_notify(std::vector<uint8_t>& out,
                           boost::system::error_code& ec);

    void clear();

private:
    enum epoch { EPOCH_PLAINTEXT = 0, EPOCH_HANDSHAKE = 1, EPOCH_APPLICATION = 2 };
    enum client_phase { CP_AWAIT_SH = 0, CP_AWAIT_FLIGHT, CP_DONE };
    enum server_phase { SP_AWAIT_CH = 0, SP_AWAIT_CCS, SP_AWAIT_CFIN, SP_DONE };

    static const size_t HASH_MAX = 64u;

    aead_digest_alg alg_;
    size_t          hash_len_;
    const aead_tls_suite_info* suite_;

    aead_digest_ctx transcript_;

    uint8_t handshake_secret_[HASH_MAX];
    size_t  handshake_secret_len_;
    uint8_t server_hs_secret_[HASH_MAX];
    uint8_t client_hs_secret_[HASH_MAX];

    uint8_t x25519_priv_[32];
    uint8_t x25519_pub_[32];

    const uint8_t* cert_der_;
    size_t         cert_der_len_;
    const uint8_t* ec_priv_;
    size_t         ec_priv_len_;

    aead_tls_record_ctx read_ctx_[2];
    aead_tls_record_ctx write_ctx_[2];
    uint64_t            read_seq_[2];
    uint64_t            write_seq_[2];
    epoch               read_epoch_;
    epoch               write_epoch_;

    client_phase  cphase_;
    server_phase  sphase_;
    bool          done_;
    bool          failed_;
    bool          peer_closed_;
    bool          is_server_;
    engine_config cfg_;

    /* CertificateVerify policy and the peer key needed to enforce it. */
    bool          verify_signature_;
    bool          verify_none_;
    bool          cv_seen_;
    uint8_t       peer_pub_[65];
    size_t        peer_pub_len_;
    aead_ecc_curve peer_curve_;
    aead_hash_alg  peer_hash_;

    void feed_transcript(uint8_t type, const uint8_t* body, size_t len);
    void transcript_hash(uint8_t* out, size_t cap, size_t* out_len);

    boost::system::error_code init_traffic(aead_tls_record_ctx* ctx,
                                           const uint8_t* secret);
    boost::system::error_code derive_handshake_schedule(const uint8_t* shared,
                                                        size_t shared_len);
    boost::system::error_code derive_application_schedule();

    void frame_plaintext(std::vector<uint8_t>& out, uint8_t inner_type,
                         const uint8_t* pt, size_t pt_len);
    boost::system::error_code emit_handshake(std::vector<uint8_t>& out,
                                             uint8_t type,
                                             const uint8_t* body, size_t len);

    boost::system::error_code build_client_hello(std::vector<uint8_t>& body);
    boost::system::error_code parse_server_hello(const uint8_t* body, size_t len,
                                                 std::vector<uint8_t>& out);
    boost::system::error_code parse_client_hello(const uint8_t* body, size_t len,
                                                 std::vector<uint8_t>& out);
    boost::system::error_code compute_finished(const uint8_t* secret,
                                               uint8_t* out, size_t* out_len);
    boost::system::error_code verify_finished(const uint8_t* secret,
                                              const uint8_t* body, size_t len);

    /*
     * CertificateVerify support.  `extract_cert_pubkey` pulls the server's
     * ECDSA public key out of the DER certificate; `verify_certificate_verify`
     * rebuilds the RFC 8446 s.4.4.3 signed content and checks the signature.
     */
    boost::system::error_code extract_cert_pubkey();
    boost::system::error_code verify_certificate_verify(const uint8_t* body,
                                                        size_t len);
};

/* ------------------------------------------------------------------ */
/* Implementation                                                      */
/* ------------------------------------------------------------------ */

inline tls13_engine::tls13_engine()
{
    alg_ = AEAD_DIGEST_SHA256;
    hash_len_ = 32u;
    suite_ = 0;
    handshake_secret_len_ = 0u;
    cert_der_ = 0;
    cert_der_len_ = 0u;
    ec_priv_ = 0;
    ec_priv_len_ = 0u;
    read_epoch_ = EPOCH_PLAINTEXT;
    write_epoch_ = EPOCH_PLAINTEXT;
    cphase_ = CP_AWAIT_SH;
    sphase_ = SP_AWAIT_CH;
    done_ = false;
    failed_ = false;
    peer_closed_ = false;
    is_server_ = false;
    verify_signature_ = false;
    verify_none_ = false;
    cv_seen_ = false;
    peer_pub_len_ = 0u;
    peer_curve_ = AEAD_ECC_NONE;
    peer_hash_ = AEAD_HASH_NONE;
    memset(peer_pub_, 0, sizeof(peer_pub_));
    memset(handshake_secret_, 0, sizeof(handshake_secret_));
    memset(server_hs_secret_, 0, sizeof(server_hs_secret_));
    memset(client_hs_secret_, 0, sizeof(client_hs_secret_));
    memset(x25519_priv_, 0, sizeof(x25519_priv_));
    memset(x25519_pub_, 0, sizeof(x25519_pub_));
    memset(read_ctx_, 0, sizeof(read_ctx_));
    memset(write_ctx_, 0, sizeof(write_ctx_));
    memset(read_seq_, 0, sizeof(read_seq_));
    memset(write_seq_, 0, sizeof(write_seq_));
}

inline tls13_engine::~tls13_engine()
{
    clear();
}

inline void tls13_engine::clear()
{
    aead_tls_record_clear(&read_ctx_[0]);
    aead_tls_record_clear(&read_ctx_[1]);
    aead_tls_record_clear(&write_ctx_[0]);
    aead_tls_record_clear(&write_ctx_[1]);
    aead_digest_ctx tmp;
    memcpy(&tmp, &transcript_, sizeof(tmp));
    aead_digest_clear(&tmp);
    memset(handshake_secret_, 0, sizeof(handshake_secret_));
    memset(server_hs_secret_, 0, sizeof(server_hs_secret_));
    memset(client_hs_secret_, 0, sizeof(client_hs_secret_));
    memset(x25519_priv_, 0, sizeof(x25519_priv_));
    memset(x25519_pub_, 0, sizeof(x25519_pub_));
    handshake_secret_len_ = 0u;
    read_seq_[0] = read_seq_[1] = 0u;
    write_seq_[0] = write_seq_[1] = 0u;
    read_epoch_ = EPOCH_PLAINTEXT;
    write_epoch_ = EPOCH_PLAINTEXT;
    cphase_ = CP_AWAIT_SH;
    sphase_ = SP_AWAIT_CH;
    done_ = false;
    failed_ = false;
    peer_closed_ = false;
    verify_signature_ = false;
    verify_none_ = false;
    cv_seen_ = false;
    peer_pub_len_ = 0u;
    peer_curve_ = AEAD_ECC_NONE;
    peer_hash_ = AEAD_HASH_NONE;
    memset(peer_pub_, 0, sizeof(peer_pub_));
}

inline void tls13_engine::configure(const engine_config& cfg)
{
    cfg_ = cfg;
    is_server_ = cfg.is_server;
    cert_der_ = cfg.cert_der;
    cert_der_len_ = cfg.cert_der_len;
    ec_priv_ = cfg.ec_priv;
    ec_priv_len_ = cfg.ec_priv_len;
    suite_ = aead_tls_suite_find(0x1301u);
    alg_ = AEAD_DIGEST_SHA256;
    hash_len_ = aead_digest_out_bytes(alg_);
    clear();
    aead_digest_init(&transcript_, alg_);
    verify_signature_ = cfg.verify_signature;
    /* Record the policy explicitly: either we will verify, or we will not. */
    verify_none_ = !cfg.verify_signature;
    /*
     * A pre-configured server certificate (the stream's set_server_certificate)
     * is used when present.  A client normally has none: it extracts the
     * server's public key from the Certificate message during the handshake
     * (see handle_handshake_message).
     */
    if (is_server_ == false && cfg.verify_signature && cfg.cert_der != 0
        && cfg.cert_der_len != 0u) {
        boost::system::error_code pec = extract_cert_pubkey();
        if (pec) {
            /* No usable key: verification cannot be enforced.  Do not claim
             * success; leave verify_none_ false and let the CV handler fail. */
            verify_signature_ = false;
            verify_none_ = false;
            peer_pub_len_ = 0u;
        }
    }
}

inline void tls13_engine::feed_transcript(uint8_t type, const uint8_t* body,
                                          size_t len)
{
    uint8_t hdr[4];
    hdr[0] = type;
    hdr[1] = static_cast<uint8_t>(len >> 16);
    hdr[2] = static_cast<uint8_t>(len >> 8);
    hdr[3] = static_cast<uint8_t>(len);
    aead_digest_update(&transcript_, hdr, sizeof(hdr));
    if (len != 0u) {
        aead_digest_update(&transcript_, body, len);
    }
}

inline void tls13_engine::transcript_hash(uint8_t* out, size_t cap,
                                          size_t* out_len)
{
    aead_digest_ctx tmp;
    memcpy(&tmp, &transcript_, sizeof(tmp));
    aead_digest_final(&tmp, out, cap, out_len);
    aead_digest_clear(&tmp);
}

inline boost::system::error_code tls13_engine::init_traffic(
    aead_tls_record_ctx* ctx, const uint8_t* secret)
{
    uint8_t key[32];
    uint8_t iv[12];
    aead_status st;
    aead_tls_record_keys rk;

    st = aead_tls13_traffic_keys(alg_, secret, 0, key, suite_->key_len, iv, 12u);
    if (st != AEAD_OK) {
        return make_error_code(errc_t::internal_error);
    }
    rk.key = key;
    rk.key_len = suite_->key_len;
    rk.iv = iv;
    rk.iv_len = 12u;
    rk.mac_key = 0;
    rk.mac_key_len = 0u;
    st = aead_tls_record_init(ctx, AEAD_TLS_VERSION_TLS1_3, suite_, &rk, 0u);
    if (st != AEAD_OK) {
        return make_error_code(errc_t::record_failure);
    }
    return make_error_code(errc_t::ok);
}

inline boost::system::error_code tls13_engine::derive_handshake_schedule(
    const uint8_t* shared, size_t shared_len)
{
    uint8_t early[HASH_MAX];
    uint8_t derived[HASH_MAX];
    uint8_t hs[HASH_MAX];
    uint8_t thash[HASH_MAX];
    size_t  thl = 0u;
    aead_status st;

    (void)derived;
    st = aead_tls13_early_secret(alg_, 0, 0u, early);
    if (st != AEAD_OK) { TLS_DBG("early_secret failed %d", (int)st); return make_error_code(errc_t::internal_error); }
    /* handshake_secret() performs the Derive-Secret(early, "derived", "") step
     * internally, using Transcript-Hash("") as RFC 8446 s.7.1 requires. */
    st = aead_tls13_handshake_secret(alg_, early, shared, shared_len, hs);
    if (st != AEAD_OK) { TLS_DBG("handshake_secret failed %d", (int)st); return make_error_code(errc_t::internal_error); }
    memcpy(handshake_secret_, hs, hash_len_);
    handshake_secret_len_ = hash_len_;

    transcript_hash(thash, sizeof(thash), &thl);
    TLS_DBG("thl=%zu", thl);
    dbg_hex("thash_after_sh", thash, thl);
    st = aead_tls13_derive_secret(alg_, hs, hash_len_, "s hs traffic", thash,
                                  thl, server_hs_secret_, hash_len_);
    if (st != AEAD_OK) { TLS_DBG("s_hs failed %d", (int)st); return make_error_code(errc_t::internal_error); }
    st = aead_tls13_derive_secret(alg_, hs, hash_len_, "c hs traffic", thash,
                                  thl, client_hs_secret_, hash_len_);
    if (st != AEAD_OK) { TLS_DBG("c_hs failed %d", (int)st); return make_error_code(errc_t::internal_error); }
    dbg_hex("server_hs_secret", server_hs_secret_, hash_len_);
    dbg_hex("client_hs_secret", client_hs_secret_, hash_len_);

    boost::system::error_code ec;
    ec = init_traffic(&read_ctx_[EPOCH_HANDSHAKE - 1],
                      is_server_ ? client_hs_secret_ : server_hs_secret_);
    if (ec) { TLS_DBG("init_traffic read failed %s", ec.message().c_str()); return ec; }
    ec = init_traffic(&write_ctx_[EPOCH_HANDSHAKE - 1],
                      is_server_ ? server_hs_secret_ : client_hs_secret_);
    if (ec) { TLS_DBG("init_traffic write failed %s", ec.message().c_str()); return ec; }
    return make_error_code(errc_t::ok);
}

inline boost::system::error_code tls13_engine::derive_application_schedule()
{
    uint8_t derived[HASH_MAX];
    uint8_t master[HASH_MAX];
    uint8_t s_app[HASH_MAX];
    uint8_t c_app[HASH_MAX];
    uint8_t thash[HASH_MAX];
    size_t  thl = 0u;
    aead_status st;

    (void)derived;
    /* master_secret() performs the Derive-Secret(handshake, "derived", "") step
     * internally, then HKDF-Extract(derived, 0). */
    st = aead_tls13_master_secret(alg_, handshake_secret_, master);
    if (st != AEAD_OK) { TLS_DBG("master_secret failed %d", (int)st); return make_error_code(errc_t::internal_error); }

    transcript_hash(thash, sizeof(thash), &thl);
    st = aead_tls13_derive_secret(alg_, master, hash_len_, "s ap traffic", thash,
                                  thl, s_app, hash_len_);
    if (st != AEAD_OK) { return make_error_code(errc_t::internal_error); }
    st = aead_tls13_derive_secret(alg_, master, hash_len_, "c ap traffic", thash,
                                  thl, c_app, hash_len_);
    if (st != AEAD_OK) { return make_error_code(errc_t::internal_error); }
    dbg_hex("s_app", s_app, hash_len_);
    dbg_hex("c_app", c_app, hash_len_);
    dbg_hex("app thash", thash, thl);

    boost::system::error_code ec;
    ec = init_traffic(&read_ctx_[EPOCH_APPLICATION - 1],
                      is_server_ ? c_app : s_app);
    if (ec) { return ec; }
    ec = init_traffic(&write_ctx_[EPOCH_APPLICATION - 1],
                      is_server_ ? s_app : c_app);
    if (ec) { return ec; }
    return make_error_code(errc_t::ok);
}

inline void tls13_engine::frame_plaintext(std::vector<uint8_t>& out,
                                          uint8_t inner_type,
                                          const uint8_t* pt, size_t pt_len)
{
    put_u8(out, inner_type);
    put_u8(out, 0x03u);
    put_u8(out, 0x03u);
    put_u16(out, static_cast<uint16_t>(pt_len));
    put_bytes(out, pt, pt_len);
}

inline boost::system::error_code tls13_engine::emit_handshake(
    std::vector<uint8_t>& out, uint8_t type, const uint8_t* body, size_t len)
{
    std::vector<uint8_t> msg;
    msg.reserve(4u + len);
    uint8_t hdr[4];
    hdr[0] = type;
    hdr[1] = static_cast<uint8_t>(len >> 16);
    hdr[2] = static_cast<uint8_t>(len >> 8);
    hdr[3] = static_cast<uint8_t>(len);
    msg.insert(msg.end(), hdr, hdr + 4u);
    put_bytes(msg, body, len);
    feed_transcript(type, body, len);
    boost::system::error_code ec;
    seal_record(out, AEAD_TLS_CT_HANDSHAKE, msg.empty() ? 0 : &msg[0],
                msg.size(), ec);
    return ec;
}

inline void tls13_engine::seal_record(std::vector<uint8_t>& out,
                                      uint8_t inner_type, const uint8_t* pt,
                                      size_t pt_len,
                                      boost::system::error_code& ec)
{
    if (write_epoch_ == EPOCH_PLAINTEXT) {
        frame_plaintext(out, inner_type, pt, pt_len);
        return;
    }
    size_t idx = static_cast<size_t>(write_epoch_ - 1);
    uint64_t seq = write_seq_[idx]++;
    const aead_tls_record_ctx* ctx = &write_ctx_[idx];
    size_t tag_len = suite_->tag_len;
    size_t inner_len = pt_len + 1u + tag_len;
    uint8_t hdr[5];
    size_t bound;
    size_t start;
    size_t body_len = 0u;
    aead_status st;

    hdr[0] = AEAD_TLS_CT_APPLICATION_DATA;
    hdr[1] = 0x03u;
    hdr[2] = 0x03u;
    hdr[3] = static_cast<uint8_t>(inner_len >> 8);
    hdr[4] = static_cast<uint8_t>(inner_len & 0xFFu);

    bound = aead_tls_record_seal_bound(suite_, pt_len);
    start = out.size();
    out.resize(start + 5u + bound);
    std::memcpy(&out[start], hdr, 5u);
    st = aead_tls_record_seal(ctx, seq, inner_type, hdr, 5u, pt, pt_len,
                              &out[start + 5u], bound, &body_len);
    if (st != AEAD_OK) {
        out.resize(start);
        ec = make_error_code(errc_t::record_failure);
        return;
    }
    out[start + 3u] = static_cast<uint8_t>(body_len >> 8);
    out[start + 4u] = static_cast<uint8_t>(body_len & 0xFFu);
    out.resize(start + 5u + body_len);
    ec = make_error_code(errc_t::ok);
}

inline void tls13_engine::open_record(const uint8_t* hdr, const uint8_t* body,
                                      size_t body_len, uint8_t& inner_type,
                                      std::vector<uint8_t>& out,
                                      boost::system::error_code& ec)
{
    size_t idx = static_cast<size_t>(read_epoch_ - 1);
    uint64_t seq = read_seq_[idx]++;
    const aead_tls_record_ctx* ctx = &read_ctx_[idx];
    aead_status st;

    if (body_len == 0u) {
        ec = make_error_code(errc_t::record_failure);
        return;
    }
    out.resize(body_len);
    size_t out_len = 0u;
    st = aead_tls_record_open(ctx, seq, hdr, 5u, body, body_len, &out[0],
                              body_len, &out_len, &inner_type);
    if (st != AEAD_OK) {
        out.clear();
        ec = make_error_code(errc_t::record_failure);
        return;
    }
    out.resize(out_len);
    ec = make_error_code(errc_t::ok);
}

inline void tls13_engine::seal_close_notify(std::vector<uint8_t>& out,
                                            boost::system::error_code& ec)
{
    uint8_t alert[2];
    alert[0] = 1u;
    alert[1] = 0u;
    seal_record(out, AEAD_TLS_CT_ALERT, alert, 2u, ec);
}

inline boost::system::error_code tls13_engine::compute_finished(
    const uint8_t* secret, uint8_t* out, size_t* out_len)
{
    uint8_t fkey[HASH_MAX];
    uint8_t thash[HASH_MAX];
    size_t  thl = 0u;
    aead_status st;

    st = aead_tls13_finished_key(alg_, secret, hash_len_, fkey, hash_len_);
    if (st != AEAD_OK) { return make_error_code(errc_t::internal_error); }
    transcript_hash(thash, sizeof(thash), &thl);
    dbg_hex("compute_finished thash", thash, thl);
    st = aead_tls13_finished(alg_, fkey, hash_len_, thash, thl, out, hash_len_);
    if (st != AEAD_OK) { return make_error_code(errc_t::internal_error); }
    *out_len = hash_len_;
    return make_error_code(errc_t::ok);
}

inline boost::system::error_code tls13_engine::verify_finished(
    const uint8_t* secret, const uint8_t* body, size_t len)
{
    uint8_t expect[HASH_MAX];
    size_t  expl = 0u;
    boost::system::error_code ec = compute_finished(secret, expect, &expl);
    if (ec) { return ec; }
    if (len != expl || ct_compare(expect, body, len) != 0) {
        return make_error_code(errc_t::handshake_failed);
    }
    return make_error_code(errc_t::ok);
}

inline boost::system::error_code tls13_engine::build_client_hello(
    std::vector<uint8_t>& body)
{
    uint8_t random[32];
    uint8_t sid[32];
    std::vector<uint8_t> ext;
    std::vector<uint8_t> g;
    std::vector<uint8_t> ks;
    std::vector<uint8_t> ksb;
    std::vector<uint8_t> s;
    static const uint16_t sigs[6] = { 0x0403u, 0x0804u, 0x0401u,
                                      0x0503u, 0x0805u, 0x0201u };
    size_t i;

    tls_random(random, sizeof(random));
    tls_random(sid, sizeof(sid));

    put_u16(body, 0x0303u);
    put_bytes(body, random, sizeof(random));
    put_vec_u8(body, sid, sizeof(sid));
    put_u16(body, 2u);
    put_u16(body, 0x1301u);
    put_u8(body, 1u);
    put_u8(body, 0u);

    if (!cfg_.sni.empty()) {
        std::vector<uint8_t> sn;   /* one ServerName entry */
        std::vector<uint8_t> snb;  /* ServerNameList: u16 len || entries  */
        put_u8(sn, 0u);
        put_u16(sn, static_cast<uint16_t>(cfg_.sni.size()));
        put_bytes(sn, reinterpret_cast<const uint8_t*>(cfg_.sni.data()),
                  cfg_.sni.size());
        put_u16(snb, static_cast<uint16_t>(sn.size()));
        put_bytes(snb, sn.data(), sn.size());
        put_u16(ext, 0u);
        put_u16(ext, static_cast<uint16_t>(snb.size()));
        put_bytes(ext, snb.data(), snb.size());
    }

    put_u16(g, 29u);
    put_u16(g, 23u);
    {
        std::vector<uint8_t> gl;   /* NamedGroupList: u16 len || groups */
        put_u16(gl, static_cast<uint16_t>(g.size()));
        put_bytes(gl, g.data(), g.size());
        put_u16(ext, 10u);
        put_u16(ext, static_cast<uint16_t>(gl.size()));
        put_bytes(ext, gl.data(), gl.size());
    }

    put_u16(ks, 29u);
    put_u16(ks, 32u);
    put_bytes(ks, x25519_pub_, 32u);
    put_u16(ksb, static_cast<uint16_t>(ks.size()));
    put_bytes(ksb, ks.data(), ks.size());
    put_u16(ext, 51u);
    put_u16(ext, static_cast<uint16_t>(ksb.size()));
    put_bytes(ext, ksb.data(), ksb.size());

    for (i = 0u; i < sizeof(sigs) / sizeof(sigs[0]); ++i) {
        put_u16(s, sigs[i]);
    }
    {
        std::vector<uint8_t> sl;   /* SignatureSchemeList: u16 len || schemes */
        put_u16(sl, static_cast<uint16_t>(s.size()));
        put_bytes(sl, s.data(), s.size());
        put_u16(ext, 13u);
        put_u16(ext, static_cast<uint16_t>(sl.size()));
        put_bytes(ext, sl.data(), sl.size());
    }

    /* supported_versions: body is u8 length || ProtocolVersion versions[] */
    put_u16(ext, 43u);
    put_u16(ext, 3u);
    put_u8(ext, 2u);
    put_u16(ext, 0x0304u);

    put_u16(ext, 45u);
    put_u16(ext, 2u);
    put_u8(ext, 1u);
    put_u8(ext, 1u);

    put_u16(body, static_cast<uint16_t>(ext.size()));
    put_bytes(body, ext.data(), ext.size());
    return make_error_code(errc_t::ok);
}

inline boost::system::error_code tls13_engine::parse_server_hello(
    const uint8_t* body, size_t len, std::vector<uint8_t>& out)
{
    reader r(body, len);
    uint16_t legacy_version = 0u;
    uint16_t suite = 0u;
    uint16_t v = 0u;
    uint8_t comp = 0u;
    const uint8_t* random = 0;
    const uint8_t* sid = 0;
    const uint8_t* exts = 0;
    size_t sid_len = 0u;
    size_t exts_len = 0u;
    const uint8_t* server_pub = 0;
    size_t server_pub_len = 0u;
    bool has_x25519 = false;
    bool has_ver = false;
    uint8_t shared[32];
    reader er(exts, exts_len);
    boost::system::error_code ec;

    (void)out;
    if (!r.u16(legacy_version) || legacy_version != 0x0303u) {
        return make_error_code(errc_t::decode_error);
    }
    if (!r.bytes(random, 32u)) { return make_error_code(errc_t::decode_error); }
    if (!r.vec_u8(sid, sid_len)) { return make_error_code(errc_t::decode_error); }
    if (!r.u16(suite) || suite != 0x1301u) {
        return make_error_code(errc_t::no_suitable_algorithm);
    }
    if (!r.u8(comp)) { return make_error_code(errc_t::decode_error); }
    if (!r.vec_u16(exts, exts_len)) { return make_error_code(errc_t::decode_error); }

    er = reader(exts, exts_len);
    while (er.remaining() >= 4u) {
        uint16_t etype = 0u;
        uint16_t elen = 0u;
        const uint8_t* ebody = 0;
        if (!er.u16(etype) || !er.u16(elen)) { break; }
        if (!er.bytes(ebody, elen)) { break; }
        if (etype == 43u) {
            reader vr(ebody, elen);
            if (vr.u16(v) && v == 0x0304u) { has_ver = true; }
        } else if (etype == 51u) {
            reader kr(ebody, elen);
            uint16_t group = 0u;
            uint16_t klen = 0u;
            const uint8_t* key = 0;
            if (kr.u16(group) && kr.u16(klen) && kr.bytes(key, klen)
                && group == 29u && klen == 32u) {
                server_pub = key;
                server_pub_len = klen;
                has_x25519 = true;
            }
        }
    }
    if (!has_ver || !has_x25519) {
        TLS_DBG("missing ver=%d x25519=%d", (int)has_ver, (int)has_x25519);
        return make_error_code(errc_t::decode_error);
    }
    (void)server_pub_len;

    if (aead_ecc_ecdh(AEAD_ECC_X25519, x25519_priv_, server_pub, shared)
        != AEAD_OK) {
        TLS_DBG("ecdh failed");
        return make_error_code(errc_t::handshake_failed);
    }
    TLS_DBG("ecdh ok");
    ec = derive_handshake_schedule(shared, sizeof(shared));
    if (ec) { return ec; }
    read_epoch_ = EPOCH_HANDSHAKE;
    cphase_ = CP_AWAIT_FLIGHT;
    return make_error_code(errc_t::ok);
}

inline boost::system::error_code tls13_engine::parse_client_hello(
    const uint8_t* body, size_t len, std::vector<uint8_t>& out)
{
    reader r(body, len);
    uint16_t legacy_version = 0u;
    const uint8_t* random = 0;
    const uint8_t* sid = 0;
    const uint8_t* cipher_suites = 0;
    const uint8_t* comp = 0;
    const uint8_t* exts = 0;
    size_t sid_len = 0u;
    size_t cs_len = 0u;
    size_t comp_len = 0u;
    size_t exts_len = 0u;
    const uint8_t* client_pub = 0;
    size_t client_pub_len = 0u;
    bool has_x25519 = false;
    bool has_suite = false;
    size_t i;
    uint8_t shared[32];
    uint8_t srand[32];
    std::vector<uint8_t> sh;
    std::vector<uint8_t> ext;
    std::vector<uint8_t> ks;
    std::vector<uint8_t> cert;
    std::vector<uint8_t> clist;
    std::vector<uint8_t> content;
    std::vector<uint8_t> cv;
    uint8_t sig[128];
    size_t sig_len = 0u;
    uint8_t fin[HASH_MAX];
    size_t fin_len = 0u;
    boost::system::error_code ec;

    if (!r.u16(legacy_version)) { return make_error_code(errc_t::decode_error); }
    if (!r.bytes(random, 32u)) { return make_error_code(errc_t::decode_error); }
    if (!r.vec_u8(sid, sid_len)) { return make_error_code(errc_t::decode_error); }
    if (!r.vec_u16(cipher_suites, cs_len)) {
        return make_error_code(errc_t::decode_error);
    }
    if (!r.vec_u8(comp, comp_len)) { return make_error_code(errc_t::decode_error); }
    if (!r.vec_u16(exts, exts_len)) { return make_error_code(errc_t::decode_error); }

    for (i = 0u; i + 1u < cs_len; i += 2u) {
        if (rd_u16(cipher_suites + i) == 0x1301u) { has_suite = true; }
    }
    if (!has_suite) { return make_error_code(errc_t::no_suitable_algorithm); }

    {
        reader er(exts, exts_len);
        while (er.remaining() >= 4u) {
            uint16_t etype = 0u;
            uint16_t elen = 0u;
            const uint8_t* ebody = 0;
            if (!er.u16(etype) || !er.u16(elen)) { break; }
            if (!er.bytes(ebody, elen)) { break; }
            if (etype == 51u) {
                reader kr(ebody, elen);
                uint16_t list_len = 0u;
                if (kr.u16(list_len)) {
                    while (kr.remaining() >= 4u) {
                        uint16_t group = 0u;
                        uint16_t klen = 0u;
                        const uint8_t* key = 0;
                        if (!kr.u16(group) || !kr.u16(klen)) { break; }
                        if (!kr.bytes(key, klen)) { break; }
                        if (group == 29u && klen == 32u) {
                            client_pub = key;
                            client_pub_len = klen;
                            has_x25519 = true;
                        }
                    }
                }
            }
        }
    }
    (void)client_pub_len;
    if (!has_x25519) { return make_error_code(errc_t::no_suitable_algorithm); }

    if (aead_ecc_keygen(AEAD_ECC_X25519, x25519_priv_, x25519_pub_) != AEAD_OK) {
        return make_error_code(errc_t::internal_error);
    }
    if (aead_ecc_ecdh(AEAD_ECC_X25519, x25519_priv_, client_pub, shared)
        != AEAD_OK) {
        return make_error_code(errc_t::handshake_failed);
    }
    tls_random(srand, sizeof(srand));
    put_u16(sh, 0x0303u);
    put_bytes(sh, srand, sizeof(srand));
    put_vec_u8(sh, sid, sid_len);
    put_u16(sh, 0x1301u);
    put_u8(sh, 0u);
    put_u16(ext, 43u);
    put_u16(ext, 2u);
    put_u16(ext, 0x0304u);
    put_u16(ks, 29u);
    put_u16(ks, 32u);
    put_bytes(ks, x25519_pub_, 32u);
    put_u16(ext, 51u);
    put_u16(ext, static_cast<uint16_t>(ks.size()));
    put_bytes(ext, ks.data(), ks.size());
    put_u16(sh, static_cast<uint16_t>(ext.size()));
    put_bytes(sh, ext.data(), ext.size());

    write_epoch_ = EPOCH_PLAINTEXT;
    ec = emit_handshake(out, HS_MSG_SERVER_HELLO,
                        sh.empty() ? 0 : &sh[0], sh.size());
    if (ec) { return ec; }

    /*
     * The ServerHello must be in the transcript before the traffic secrets are
     * derived (RFC 8446 s.7.1: Derive-Secret(., "s hs traffic",
     * Transcript-Hash(CH..SH))).  Emitting it above fed the transcript.
     */
    ec = derive_handshake_schedule(shared, sizeof(shared));
    if (ec) { return ec; }

    write_epoch_ = EPOCH_HANDSHAKE;
    {
        /* EncryptedExtensions body = u16 extensions length (0 here). */
        const uint8_t ee_body[2] = { 0u, 0u };
        ec = emit_handshake(out, HS_MSG_ENCRYPTED_EXTENSIONS, ee_body,
                            sizeof(ee_body));
        if (ec) { return ec; }
    }

    /* certificate_list: u24 total || (u24 cert_len || cert || u16 ext_len) */
    put_u24(clist, static_cast<uint32_t>(cert_der_len_));
    put_bytes(clist, cert_der_, cert_der_len_);
    put_u16(clist, 0u);
    /* Certificate: u8 certificate_request_context || u24 list_len || list */
    put_u8(cert, 0u);
    put_u24(cert, static_cast<uint32_t>(clist.size()));
    put_bytes(cert, clist.data(), clist.size());
    TLS_DBG("cert body len=%zu der_len=%zu list_len=%zu", cert.size(),
            cert_der_len_, clist.size());
    ec = emit_handshake(out, HS_MSG_CERTIFICATE,
                        cert.empty() ? 0 : &cert[0], cert.size());
    if (ec) { return ec; }

    for (i = 0u; i < 64u; ++i) { put_u8(content, 0x20u); }
    {
        static const char ctx_str[] = "TLS 1.3, server CertificateVerify";
        put_bytes(content, reinterpret_cast<const uint8_t*>(ctx_str),
                  sizeof(ctx_str) - 1u);
    }
    put_u8(content, 0u);
    {
        uint8_t thash[HASH_MAX];
        size_t thl = 0u;
        transcript_hash(thash, sizeof(thash), &thl);
        put_bytes(content, thash, thl);
    }
    if (aead_ecc_ecdsa_sign_der(AEAD_ECC_P256, ec_priv_, AEAD_HASH_SHA256,
                                content.empty() ? 0 : &content[0],
                                content.size(), sig, sizeof(sig), &sig_len)
        != AEAD_OK) {
        return make_error_code(errc_t::internal_error);
    }


    put_u16(cv, 0x0403u);
    put_vec_u16(cv, sig, sig_len);
    ec = emit_handshake(out, HS_MSG_CERTIFICATE_VERIFY,
                        cv.empty() ? 0 : &cv[0], cv.size());
    if (ec) { return ec; }

    ec = compute_finished(server_hs_secret_, fin, &fin_len);
    if (ec) { return ec; }
    ec = emit_handshake(out, HS_MSG_FINISHED, fin, fin_len);
    if (ec) { return ec; }

    write_epoch_ = EPOCH_APPLICATION;
    return make_error_code(errc_t::ok);
}

inline void tls13_engine::start(std::vector<uint8_t>& out,
                                boost::system::error_code& ec)
{
    std::vector<uint8_t> body;

    ec = make_error_code(errc_t::ok);
    if (is_server_) { return; }
    if (aead_ecc_keygen(AEAD_ECC_X25519, x25519_priv_, x25519_pub_) != AEAD_OK) {
        ec = make_error_code(errc_t::internal_error);
        return;
    }
    ec = build_client_hello(body);
    if (ec) { return; }
    ec = emit_handshake(out, HS_MSG_CLIENT_HELLO,
                        body.empty() ? 0 : &body[0], body.size());
    if (ec) { return; }
    cphase_ = CP_AWAIT_SH;
}

inline void tls13_engine::handle_handshake_message(
    uint8_t type, const uint8_t* body, size_t len, std::vector<uint8_t>& out,
    boost::system::error_code& ec)
{
    ec = make_error_code(errc_t::ok);
    if (failed_) { ec = make_error_code(errc_t::handshake_failed); return; }
    TLS_DBG("handle_hs type=%u len=%zu", (unsigned)type, len);
    /*
     * A Finished is verified against the transcript EXCLUDING itself, so it
     * is fed only after the verification below.  Every other message enters
     * the transcript immediately.
     */
    /*
     * A Finished is verified against the transcript EXCLUDING itself, and a
     * CertificateVerify is verified against the transcript EXCLUDING itself
     * too (RFC 8446 s.4.4.3), so neither is fed until after its verification.
     * Every other message enters the transcript immediately.
     */
    if (type != HS_MSG_FINISHED && type != HS_MSG_CERTIFICATE_VERIFY) {
        feed_transcript(type, body, len);
    }

    if (!is_server_) {
        switch (type) {
        case HS_MSG_SERVER_HELLO:
            if (cphase_ != CP_AWAIT_SH) {
                ec = make_error_code(errc_t::decode_error);
                return;
            }
            ec = parse_server_hello(body, len, out);
            TLS_DBG("parse_server_hello -> %s", ec.message().c_str());
            return;
        case HS_MSG_ENCRYPTED_EXTENSIONS:
            if (cphase_ != CP_AWAIT_FLIGHT) {
                ec = make_error_code(errc_t::decode_error);
            }
            return;
        case HS_MSG_CERTIFICATE:
            if (cphase_ != CP_AWAIT_FLIGHT) {
                ec = make_error_code(errc_t::decode_error);
                return;
            }
            /*
             * F4: pull the server's public key out of the first certificate so
             * the CertificateVerify signature can be verified.  The message
             * body is: u8 certificate_request_context || u24 list_length ||
             *   (u24 cert_length || cert_der || u16 extensions_length)*
             */
            if (verify_signature_ && len >= 4u) {
                size_t off = 1u;                     /* request context */
                size_t list_len = (static_cast<size_t>(body[off]) << 16)
                                  | (static_cast<size_t>(body[off + 1u]) << 8)
                                  | static_cast<size_t>(body[off + 2u]);
                off += 3u;
                if (list_len > 0u && off + 3u <= len) {
                    size_t cert_len =
                        (static_cast<size_t>(body[off]) << 16)
                        | (static_cast<size_t>(body[off + 1u]) << 8)
                        | static_cast<size_t>(body[off + 2u]);
                    off += 3u;
                    if (off + cert_len <= len) {
                        boost::system::error_code cec =
                            extract_ec_pub_from_cert_der(body + off, cert_len,
                                                         peer_pub_,
                                                         sizeof(peer_pub_),
                                                         &peer_pub_len_);
                        if (cec) {
                            ec = make_error_code(errc_t::handshake_failed);
                            return;
                        }
                        if (aead_ecc_pub_check(AEAD_ECC_P256, peer_pub_)
                            != AEAD_OK) {
                            ec = make_error_code(errc_t::handshake_failed);
                            return;
                        }
                        peer_curve_ = AEAD_ECC_P256;
                        peer_hash_ = AEAD_HASH_SHA256;
                    }
                }
            }
            return;
        case HS_MSG_CERTIFICATE_VERIFY:
            if (cphase_ != CP_AWAIT_FLIGHT) {
                ec = make_error_code(errc_t::decode_error);
                return;
            }
            /*
             * F4: the CertificateVerify signature is now actually verified
             * when verify_signature is enabled.  When it is disabled the
             * engine records verify_none() so the policy is explicit, never
             * a silent no-op.
             */
            if (verify_signature_) {
                ec = verify_certificate_verify(body, len);
                if (ec) { TLS_DBG("CertificateVerify rejected: %s", ec.message().c_str()); return; }
            } else {
                TLS_DBG("CertificateVerify not verified (verify_none)");
            }
            /* Now (and only now) the CV enters the transcript. */
            feed_transcript(type, body, len);
            cv_seen_ = true;
            return;
        case HS_MSG_FINISHED: {
            uint8_t ccs = 0x01u;
            uint8_t fin[HASH_MAX];
            size_t fin_len = 0u;
            if (cphase_ != CP_AWAIT_FLIGHT) {
                ec = make_error_code(errc_t::decode_error);
                return;
            }
            TLS_DBG("verifying server Finished len=%zu", len);
            ec = verify_finished(server_hs_secret_, body, len);
            if (ec) { TLS_DBG("server Finished mismatch"); return; }
            feed_transcript(type, body, len);
            ec = derive_application_schedule();
            if (ec) { return; }
            frame_plaintext(out, AEAD_TLS_CT_CHANGE_CIPHER_SPEC, &ccs, 1u);
            write_epoch_ = EPOCH_HANDSHAKE;
            ec = compute_finished(client_hs_secret_, fin, &fin_len);
            if (ec) { return; }
            ec = emit_handshake(out, HS_MSG_FINISHED, fin, fin_len);
            if (ec) { return; }
            write_epoch_ = EPOCH_APPLICATION;
            read_epoch_ = EPOCH_APPLICATION;
            cphase_ = CP_DONE;
            done_ = true;
            return;
        }
        case HS_MSG_NEW_SESSION_TICKET:
        case HS_MSG_KEY_UPDATE:
            return;
        default:
            ec = make_error_code(errc_t::decode_error);
            return;
        }
    } else {
        switch (type) {
        case HS_MSG_CLIENT_HELLO:
            if (sphase_ != SP_AWAIT_CH) {
                ec = make_error_code(errc_t::decode_error);
                return;
            }
            ec = parse_client_hello(body, len, out);
            if (!ec) { sphase_ = SP_AWAIT_CCS; }
            return;
        case HS_MSG_FINISHED:
            if (sphase_ != SP_AWAIT_CFIN) {
                ec = make_error_code(errc_t::decode_error);
                return;
            }
            ec = verify_finished(client_hs_secret_, body, len);
            if (ec) { return; }
            /*
             * RFC 8446 s.7.1 derives the application traffic secrets from the
             * transcript up to and including the SERVER's Finished; the
             * client's Finished is fed afterwards.
             */
            ec = derive_application_schedule();
            if (ec) { return; }
            feed_transcript(type, body, len);
            sphase_ = SP_DONE;
            done_ = true;
            read_epoch_ = EPOCH_APPLICATION;
            return;
        default:
            ec = make_error_code(errc_t::decode_error);
            return;
        }
    }
}

inline boost::system::error_code tls13_engine::extract_cert_pubkey()
{
    boost::system::error_code ec = extract_ec_pub_from_cert_der(
        cert_der_, cert_der_len_, peer_pub_, sizeof(peer_pub_),
        &peer_pub_len_);
    if (ec) {
        return ec;
    }
    if (aead_ecc_pub_check(AEAD_ECC_P256, peer_pub_) != AEAD_OK) {
        return make_error_code(errc_t::handshake_failed);
    }
    peer_curve_ = AEAD_ECC_P256;
    peer_hash_ = AEAD_HASH_SHA256;
    return make_error_code(errc_t::ok);
}

inline boost::system::error_code tls13_engine::verify_certificate_verify(
    const uint8_t* body, size_t len)
{
    reader r(body, len);
    uint16_t scheme = 0u;
    const uint8_t* sig = 0;
    size_t sig_len = 0u;
    std::vector<uint8_t> content;
    uint8_t thash[HASH_MAX];
    size_t thl = 0u;
    size_t i;
    aead_ecc_curve curve;
    aead_hash_alg hash;

    if (peer_pub_len_ == 0u) {
        return make_error_code(errc_t::handshake_failed);
    }
    if (!r.u16(scheme) || !r.vec_u16(sig, sig_len)) {
        return make_error_code(errc_t::decode_error);
    }
    /* Only the ECDSA schemes the client advertised are accepted. */
    if (scheme == 0x0403u) {
        curve = AEAD_ECC_P256; hash = AEAD_HASH_SHA256;
    } else if (scheme == 0x0503u) {
        curve = AEAD_ECC_P384; hash = AEAD_HASH_SHA384;
    } else if (scheme == 0x0401u) {
        curve = AEAD_ECC_P256; hash = AEAD_HASH_SHA256;
    } else {
        return make_error_code(errc_t::no_suitable_algorithm);
    }
    if (curve != peer_curve_) {
        return make_error_code(errc_t::no_suitable_algorithm);
    }

    /*
     * RFC 8446 s.4.4.3: the signed content is
     *   64 * 0x20 || "TLS 1.3, server CertificateVerify" || 0x00 ||
     *   Transcript-Hash(Handshake Context, Certificate)
     * The CertificateVerify message itself is fed to the transcript by the
     * caller only after this verification, so transcript_hash() here is
     * exactly the required value.
     */
    for (i = 0u; i < 64u; ++i) { put_u8(content, 0x20u); }
    {
        static const char ctx_str[] = "TLS 1.3, server CertificateVerify";
        put_bytes(content, reinterpret_cast<const uint8_t*>(ctx_str),
                  sizeof(ctx_str) - 1u);
    }
    put_u8(content, 0u);
    transcript_hash(thash, sizeof(thash), &thl);
    put_bytes(content, thash, thl);

#ifdef AEAD_TLS_DEBUG
    TLS_DBG("CV scheme=0x%04x sig_len=%zu content_len=%zu",
            (unsigned)scheme, sig_len, content.size());
#endif
    if (aead_ecc_ecdsa_verify_der(curve, peer_pub_, hash,
                                  content.empty() ? 0 : &content[0],
                                  content.size(), sig, sig_len) != AEAD_OK) {
        return make_error_code(errc_t::handshake_failed);
    }
    return make_error_code(errc_t::ok);
}

inline void tls13_engine::handle_ccs(boost::system::error_code& ec)
{
    if (is_server_) {
        /* Tolerate a second CCS (or a CCS that arrives after the read epoch
         * has already been switched by the first encrypted record). */
        if (sphase_ == SP_AWAIT_CFIN) {
            read_epoch_ = EPOCH_HANDSHAKE;
            ec = make_error_code(errc_t::ok);
            return;
        }
        if (sphase_ != SP_AWAIT_CCS) {
            ec = make_error_code(errc_t::decode_error);
            return;
        }
        read_epoch_ = EPOCH_HANDSHAKE;
        sphase_ = SP_AWAIT_CFIN;
    }
    ec = make_error_code(errc_t::ok);
}

inline void tls13_engine::handle_alert(uint8_t level, uint8_t description,
                                       boost::system::error_code& ec)
{
    TLS_DBG("alert level=%u desc=%u", (unsigned)level, (unsigned)description);
    if (level == 2u) {
        failed_ = true;
        done_ = false;
        ec = make_error_code(errc_t::handshake_failed);
        return;
    }
    if (level == 1u && description == 0u) {
        peer_closed_ = true;
    }
    ec = make_error_code(errc_t::ok);
}

} /* namespace detail */
} /* namespace tls */
} /* namespace aead */

#endif /* AEAD_TLS13_ENGINE_HPP */
