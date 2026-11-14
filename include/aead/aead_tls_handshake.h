/*
 * aead_tls_handshake.h -- L2 handshake state machine for the Boost.Asio
 * integration (see docs/superpowers/specs/2026-10-24-tls-async-design.md).
 *
 * This layer is TRANSPORT-INDEPENDENT and pure memory: it reads received
 * handshake messages, writes the handshake messages it owns (Finished, CCS),
 * and reports the next required action as an event.  Fragmentation, framing
 * and sockets belong to L3 (aead::tls::stream), never here.
 *
 * The message ordering and the Transcript-Hash follow RFC 8446 s.4.4.1 and
 * RFC 5246 s.7.4.9 exactly; the Finished construction follows RFC 8446 s.4.4.3
 * and RFC 5246 s.7.4.9; the key schedule follows RFC 8446 s.7.1 and
 * RFC 5246 s.6.3/s.8.1.  Every construction is byte-exact against RFC 8448 and
 * against OpenSSL 3.0.13.
 *
 * Scope note: this header does not implement certificate verification or
 * extension negotiation; the caller owns the extension-bearing messages
 * (ClientHello, ServerHello, Certificate, ...) and feeds them through
 * aead_tls_handshake_step() so they enter the transcript.
 */

#ifndef AEAD_TLS_HANDSHAKE_H
#define AEAD_TLS_HANDSHAKE_H

#include "aead_common.h"
#include "aead_digest.h"
#include "aead_kdf.h"
#include "aead_tls.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Handshake message types (RFC 8446 s.4, RFC 5246 s.7.4).  These are the
 * one-byte `msg_type` values that prefix every handshake message; the
 * ChangeCipherSpec value 20 is deliberately absent because it is a RECORD
 * content type, not a handshake message, and never enters the transcript.
 */
#define AEAD_TLS_HS_MSG_HELLO_REQUEST        0u
#define AEAD_TLS_HS_MSG_CLIENT_HELLO         1u
#define AEAD_TLS_HS_MSG_SERVER_HELLO         2u
#define AEAD_TLS_HS_MSG_NEW_SESSION_TICKET   4u
#define AEAD_TLS_HS_MSG_END_OF_EARLY_DATA    5u
#define AEAD_TLS_HS_MSG_ENCRYPTED_EXTENSIONS 8u
#define AEAD_TLS_HS_MSG_CERTIFICATE          11u
#define AEAD_TLS_HS_MSG_SERVER_KEY_EXCHANGE  12u
#define AEAD_TLS_HS_MSG_CERTIFICATE_REQUEST  13u
#define AEAD_TLS_HS_MSG_SERVER_HELLO_DONE    14u
#define AEAD_TLS_HS_MSG_CERTIFICATE_VERIFY   15u
#define AEAD_TLS_HS_MSG_CLIENT_KEY_EXCHANGE  16u
#define AEAD_TLS_HS_MSG_FINISHED             20u
#define AEAD_TLS_HS_MSG_KEY_UPDATE           24u

typedef enum aead_tls_hs_role {
    AEAD_TLS_HS_CLIENT = 0,
    AEAD_TLS_HS_SERVER = 1
} aead_tls_hs_role;

/* Coarse phase, reported by aead_tls_handshake_state(). */
typedef enum aead_tls_hs_state {
    AEAD_TLS_HS_STATE_INIT = 0,
    AEAD_TLS_HS_STATE_CLIENT_HELLO,
    AEAD_TLS_HS_STATE_SERVER_HELLO,
    AEAD_TLS_HS_STATE_SERVER_FLIGHT,
    AEAD_TLS_HS_STATE_CLIENT_FLIGHT,
    AEAD_TLS_HS_STATE_HANDSHAKE_DONE,
    AEAD_TLS_HS_STATE_CONNECTED,
    AEAD_TLS_HS_STATE_CLOSED,
    AEAD_TLS_HS_STATE_FAILED
} aead_tls_hs_state;

/* State-machine output event (the only thing L3 needs to branch on). */
typedef enum aead_tls_hs_event {
    AEAD_TLS_HS_WANT_READ = 0,   /* need more bytes from the peer            */
    AEAD_TLS_HS_WANT_WRITE,      /* out[] holds a complete message to send   */
    AEAD_TLS_HS_DONE,            /* handshake complete; use the record layer */
    AEAD_TLS_HS_ERROR            /* protocol violation                       */
} aead_tls_hs_event;

/*
 * Key-derivation milestones (see aead_tls_handshake_secret()).
 *
 * EARLY / HANDSHAKE / APPLICATION / COMPLETE are the coarse milestones;
 * APPLICATION is direction-dependent (the server gets s_ap, the client c_ap).
 * The C_/S_ bits additionally expose the individual directional traffic
 * secrets so an L3 caller can key each direction explicitly:
 *   C_HS / S_HS  client / server handshake traffic secret (RFC 8446 s.7.1)
 *   C_AP / S_AP  client / server application traffic secret (RFC 8446 s.7.1)
 */
#define AEAD_TLS_HS_MILESTONE_EARLY        0x01u
#define AEAD_TLS_HS_MILESTONE_HANDSHAKE    0x02u
#define AEAD_TLS_HS_MILESTONE_APPLICATION  0x04u
#define AEAD_TLS_HS_MILESTONE_COMPLETE     0x08u
#define AEAD_TLS_HS_MILESTONE_C_HS         0x10u
#define AEAD_TLS_HS_MILESTONE_S_HS         0x20u
#define AEAD_TLS_HS_MILESTONE_C_AP         0x40u
#define AEAD_TLS_HS_MILESTONE_S_AP         0x80u

#define AEAD_TLS_HS_SECRET_MAX 64u

/*
 * Secrets the state machine needs.  `ecdhe_shared` is the TLS 1.3 ECDHE
 * shared secret; `premaster_secret` is the TLS 1.2 pre-master secret; `psk`
 * is the TLS 1.3 resumption PSK (may be NULL/0 for a full handshake).
 * The two randoms are the ClientHello.random and ServerHello.random.
 */
typedef struct aead_tls_hs_keys {
    const uint8_t *ecdhe_shared;
    size_t          ecdhe_shared_len;
    const uint8_t *premaster_secret;
    size_t          premaster_secret_len;
    const uint8_t *psk;
    size_t          psk_len;
    const uint8_t  *client_random;
    const uint8_t  *server_random;
} aead_tls_hs_keys;

/*
 * Layout, 1408 bytes, align 64:
 *   header 832 (magic/version/role/slot/flags/milestones + 9 secrets of 64
 *              + TLS 1.2 master_secret + ECDHE shared + premaster + randoms)
 *   pad 64
 *   transcript digest context 512 (64-byte aligned)
 */
#define AEAD_TLS_HANDSHAKE_CTX_BYTES 1408u
#define AEAD_TLS_HANDSHAKE_CTX_ALIGN 64u

typedef struct aead_tls_handshake {
    AEAD_ALIGN(AEAD_TLS_HANDSHAKE_CTX_ALIGN)
        uint8_t opaque[AEAD_TLS_HANDSHAKE_CTX_BYTES];
} aead_tls_handshake;

/*
 * Initialise the state machine.  `version` is AEAD_TLS_VERSION_TLS1_2 or
 * _TLS1_3; `suite` may be NULL (the transcript and Finished do not depend on
 * it); `keys` may be NULL when the caller will provide them later with
 * aead_tls_handshake_set_keys().
 *
 * Key inputs that would not fit are rejected, not truncated:
 * `ecdhe_shared_len` must be <= AEAD_TLS_HS_SECRET_MAX and
 * `premaster_secret_len` must be <= 48.  Returns AEAD_ERR_INVALID_ARG for any
 * other combination and zeroises hs.
 */
AEAD_API aead_status aead_tls_handshake_init(aead_tls_handshake *hs,
                                             aead_tls_hs_role role,
                                             uint16_t version,
                                             aead_digest_alg alg,
                                             const aead_tls_suite_info *suite,
                                             const aead_tls_hs_keys *keys);

/*
 * Supply (or replace) the raw key inputs after aead_tls_handshake_init() was
 * called with keys == NULL, and (re)derive the TLS 1.3 early secret.  The same
 * length limits as init() apply.  This is intended for the "caller will set the
 * secrets later" path: feed no handshake messages first.
 */
AEAD_API aead_status aead_tls_handshake_set_keys(aead_tls_handshake *hs,
                                                 const aead_tls_hs_keys *keys);

/*
 * Drive the state machine.
 *
 *   in / in_len   zero or more COMPLETE handshake messages (4-byte header +
 *                 body), each either received from the peer or sent by us.
 *                 NULL/0 means "produce the next outbound message".
 *   out / out_cap  where a complete outbound handshake message is written
 *                 when the return value is AEAD_TLS_HS_WANT_WRITE.
 *
 * The function feeds every message into the Transcript-Hash (including its
 * header), advances the message-order state machine, runs the key schedule at
 * each milestone, and returns the next required action.  When an outbound
 * message is due but out_cap cannot hold it, AEAD_TLS_HS_ERROR is returned:
 * the message stays owed and can be produced again with a larger buffer.
 */
AEAD_API aead_tls_hs_event aead_tls_handshake_step(aead_tls_handshake *hs,
                                                   const uint8_t *in,
                                                   size_t in_len,
                                                   uint8_t *out,
                                                   size_t out_cap,
                                                   size_t *out_len);

/* Record a ChangeCipherSpec received from the peer.  It never enters the
 * transcript (RFC 5246 s.7.4.9 / RFC 8446 s.4.1.2); the FSM only checks the
 * phase permits it.  This is deliberately independent of the ChangeCipherSpec
 * the FSM emits for its own flight: recording a received CCS never suppresses
 * the CCS the FSM still owes. */
AEAD_API aead_status aead_tls_handshake_change_cipher_spec(aead_tls_handshake *hs);

/* Record an alert: fatal (level 2) fails the handshake, warning (level 1)
 * closes it unless the handshake already completed. */
AEAD_API aead_status aead_tls_handshake_alert(aead_tls_handshake *hs,
                                              uint8_t level,
                                              uint8_t description);

/* Current Transcript-Hash (RFC 8446 s.4.4.1). */
AEAD_API aead_status aead_tls_handshake_transcript_hash(aead_tls_handshake *hs,
                                                       uint8_t *out,
                                                       size_t out_cap,
                                                       size_t *out_len);

/* Compute the Finished verify_data for `is_client` (12 bytes TLS 1.2, HashLen
 * TLS 1.3).  The transcript must NOT yet include this Finished. */
AEAD_API aead_status aead_tls_handshake_finished(aead_tls_handshake *hs,
                                                 int is_client,
                                                 uint8_t *out,
                                                 size_t out_len);

/* Constant-time compare of a received Finished against the computed one.
 * `verify_len` must equal the protocol verify_data length (HashLen for TLS 1.3,
 * 12 bytes for TLS 1.2); any other length is AEAD_ERR_INVALID_ARG. */
AEAD_API aead_status aead_tls_handshake_verify_finished(aead_tls_handshake *hs,
                                                         int is_client,
                                                         const uint8_t *verify_data,
                                                         size_t verify_len);

/* Copy a derived secret.  `milestone` is AEAD_TLS_HS_MILESTONE_*; APPLICATION
 * is direction-dependent (server -> s_ap, client -> c_ap).  Returns
 * AEAD_ERR_STATE before the milestone is reached, for TLS 1.2 APPLICATION /
 * COMPLETE (which have no such secret), or after a fatal alert. */
AEAD_API aead_status aead_tls_handshake_secret(const aead_tls_handshake *hs,
                                               unsigned milestone,
                                               uint8_t *out,
                                               size_t out_cap,
                                               size_t *out_len);

AEAD_API aead_tls_hs_state aead_tls_handshake_state(const aead_tls_handshake *hs);
AEAD_API aead_tls_hs_role aead_tls_handshake_role(const aead_tls_handshake *hs);
AEAD_API uint16_t aead_tls_handshake_version(const aead_tls_handshake *hs);
AEAD_API unsigned aead_tls_handshake_milestones(const aead_tls_handshake *hs);
AEAD_API void aead_tls_handshake_clear(aead_tls_handshake *hs);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* AEAD_TLS_HANDSHAKE_H */
