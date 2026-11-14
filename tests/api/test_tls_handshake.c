/*
 * test_tls_handshake.c -- L2 handshake state machine (SP5a).
 *
 * Vector source: tests/api/rfc8448_msgs.h, extracted from RFC 8448 section 3
 * by build/sp5-tls/extract_rfc8448.py.  The transcript hashes and the
 * Finished values are the RFC's own.
 *
 * The state machine is transport independent: every message is fed in whole
 * (4-byte header + body) and the FSM reports WANT_READ / WANT_WRITE / DONE /
 * ERROR.  This file drives the RFC 8448 simple 1-RTT handshake end to end.
 */
#include "hexio.h"
#include "runner.h"

#include <aead/aead_tls_handshake.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "rfc8448_msgs.h"
#include "sp5_tls_vectors.h"

#define BIG 4096u

static size_t dec(const char *hex, uint8_t *buf, size_t cap)
{
    size_t n = 0u;

    if (hex == NULL) {
        return 0u;
    }
    if (aead_hex_decode(hex, buf, cap, &n) != 0) {
        AEAD_CHECK_MSG(0, "bad hex in test table");
        return 0u;
    }
    return n;
}

static void expect_hex(const char *what, const uint8_t *got, size_t got_len,
                       const char *want_hex)
{
    uint8_t want[BIG];
    size_t want_len = dec(want_hex, want, sizeof(want));

    if (got_len != want_len) {
        AEAD_CHECK_MSG(0, what);
        AEAD_CHECK_EQ_U64(got_len, want_len);
        return;
    }
    AEAD_CHECK_EQ_MEM(got, want, want_len);
}

static aead_tls_hs_event step(aead_tls_handshake *hs, const uint8_t *in,
                              size_t in_len, uint8_t *out, size_t cap,
                              size_t *out_len)
{
    return aead_tls_handshake_step(hs, in, in_len, out, cap, out_len);
}

/* Build a complete handshake message (4-byte header + body). */
static size_t mkmsg(uint8_t *buf, size_t cap, uint8_t type, const uint8_t *body,
                    size_t body_len)
{
    if (cap < 4u + body_len) {
        return 0u;
    }
    buf[0] = type;
    buf[1] = (uint8_t)((body_len >> 16) & 0xFFu);
    buf[2] = (uint8_t)((body_len >> 8) & 0xFFu);
    buf[3] = (uint8_t)(body_len & 0xFFu);
    if (body_len != 0u) {
        memcpy(buf + 4u, body, body_len);
    }
    return 4u + body_len;
}

/* ------------------------------------------------------------------ */
/* RFC 8448 section 3: simple 1-RTT handshake, client role             */
/* ------------------------------------------------------------------ */

AEAD_TEST(tls_hs_rfc8448_client)
{
    static const uint8_t shared[32] = {
        0x8b, 0xd4, 0x05, 0x4f, 0xb5, 0x5b, 0x9d, 0x63, 0xfd, 0xfb, 0xac,
        0xf9, 0xf0, 0x4b, 0x9f, 0x0d, 0x35, 0xe6, 0xd6, 0x3f, 0x53, 0x75,
        0x63, 0xef, 0xd4, 0x62, 0x72, 0x90, 0x0f, 0x89, 0x49, 0x2d
    };
    aead_tls_handshake hs;
    aead_tls_hs_keys keys;
    uint8_t out[128];
    uint8_t thash[32];
    uint8_t sec[64];
    size_t out_len = 0;
    size_t sec_len = 0;

    memset(&keys, 0, sizeof(keys));
    keys.ecdhe_shared = shared;
    keys.ecdhe_shared_len = sizeof(shared);

    AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_CLIENT,
                                       AEAD_TLS_VERSION_TLS1_3,
                                       AEAD_DIGEST_SHA256, NULL, &keys)
               == AEAD_OK);
    AEAD_CHECK(aead_tls_handshake_state(&hs) == AEAD_TLS_HS_STATE_INIT);

    AEAD_CHECK(step(&hs, rfc8448_clienthello, sizeof(rfc8448_clienthello), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_serverhello, sizeof(rfc8448_serverhello), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);

    AEAD_CHECK(aead_tls_handshake_transcript_hash(&hs, thash, sizeof(thash),
                                                  NULL) == AEAD_OK);
    expect_hex("RFC 8448 transcript after ServerHello", thash, sizeof(thash),
               "860c06edc07858ee8e78f0e7428c58edd6b43f2ca3e6e95f02ed063cf0e1cad8");
    AEAD_CHECK(aead_tls_handshake_milestones(&hs)
               & AEAD_TLS_HS_MILESTONE_HANDSHAKE);

    /* handshake secret must match RFC 8448 (1dc826e9...). */
    AEAD_CHECK(aead_tls_handshake_secret(&hs, AEAD_TLS_HS_MILESTONE_HANDSHAKE,
                                         sec, sizeof(sec), &sec_len)
               == AEAD_OK);
    expect_hex("RFC 8448 handshake secret", sec, sec_len,
               "1dc826e93606aa6fdc0aadc12f741b01046aa6b99f691ed221a9f0ca043fbeac");

    AEAD_CHECK(step(&hs, rfc8448_encryptedextensions,
                    sizeof(rfc8448_encryptedextensions), out, sizeof(out),
                    &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_certificate, sizeof(rfc8448_certificate), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_certificateverify,
                    sizeof(rfc8448_certificateverify), out, sizeof(out),
                    &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_finished, sizeof(rfc8448_finished), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_WRITE);

    AEAD_CHECK(aead_tls_handshake_transcript_hash(&hs, thash, sizeof(thash),
                                                  NULL) == AEAD_OK);
    expect_hex("RFC 8448 transcript after server Finished", thash,
               sizeof(thash),
               "9608102a0f1ccc6db6250b7b7e417b1a000eaada3daae4777a7686c9ff83df13");
    AEAD_CHECK(aead_tls_handshake_milestones(&hs)
               & AEAD_TLS_HS_MILESTONE_APPLICATION);

    /* The FSM owns the client Finished; it must equal RFC 8448's. */
    AEAD_CHECK_EQ_U64(out_len, 4u + 32u);
    expect_hex("RFC 8448 client Finished", out, out_len,
               "14000020a8ec436d677634ae525ac1fcebe11a039ec17694fac6e98527b642f2edd5ce61");

    AEAD_CHECK(step(&hs, out, out_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_DONE);
    AEAD_CHECK(aead_tls_handshake_state(&hs) == AEAD_TLS_HS_STATE_CONNECTED);
    AEAD_CHECK(aead_tls_handshake_transcript_hash(&hs, thash, sizeof(thash),
                                                  NULL) == AEAD_OK);
    expect_hex("RFC 8448 transcript after client Finished", thash,
               sizeof(thash),
               "209145a96ee8e2a122ff810047cc952684658d6049e86429426db87c54ad143d");

    /* Post-handshake NewSessionTicket is accepted. */
    AEAD_CHECK(step(&hs, rfc8448_newsessionticket,
                    sizeof(rfc8448_newsessionticket), out, sizeof(out),
                    &out_len) == AEAD_TLS_HS_DONE);
    aead_tls_handshake_clear(&hs);
}

/* ------------------------------------------------------------------ */
/* RFC 8448 section 3: server role (produces the server Finished)      */
/* ------------------------------------------------------------------ */

AEAD_TEST(tls_hs_rfc8448_server)
{
    static const uint8_t shared[32] = {
        0x8b, 0xd4, 0x05, 0x4f, 0xb5, 0x5b, 0x9d, 0x63, 0xfd, 0xfb, 0xac,
        0xf9, 0xf0, 0x4b, 0x9f, 0x0d, 0x35, 0xe6, 0xd6, 0x3f, 0x53, 0x75,
        0x63, 0xef, 0xd4, 0x62, 0x72, 0x90, 0x0f, 0x89, 0x49, 0x2d
    };
    aead_tls_handshake hs;
    aead_tls_hs_keys keys;
    uint8_t out[128];
    size_t out_len = 0;

    memset(&keys, 0, sizeof(keys));
    keys.ecdhe_shared = shared;
    keys.ecdhe_shared_len = sizeof(shared);

    AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_SERVER,
                                       AEAD_TLS_VERSION_TLS1_3,
                                       AEAD_DIGEST_SHA256, NULL, &keys)
               == AEAD_OK);

    /* Server receives ClientHello, sends its flight (caller owns SH/EE/Cert/CV). */
    AEAD_CHECK(step(&hs, rfc8448_clienthello, sizeof(rfc8448_clienthello), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_serverhello, sizeof(rfc8448_serverhello), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_encryptedextensions,
                    sizeof(rfc8448_encryptedextensions), out, sizeof(out),
                    &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_certificate, sizeof(rfc8448_certificate), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    /* Feeding CertificateVerify completes the server flight; the FSM emits
     * the server Finished. */
    AEAD_CHECK(step(&hs, rfc8448_certificateverify,
                    sizeof(rfc8448_certificateverify), out, sizeof(out),
                    &out_len) == AEAD_TLS_HS_WANT_WRITE);
    AEAD_CHECK_EQ_U64(out_len, sizeof(rfc8448_finished));
    AEAD_CHECK_EQ_MEM(out, rfc8448_finished, out_len);

    AEAD_CHECK(step(&hs, out, out_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_finished_2, sizeof(rfc8448_finished_2), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_DONE);
    aead_tls_handshake_clear(&hs);
}

/* ------------------------------------------------------------------ */
/* TLS 1.2 state machine + master secret (composition vector)         */
/* ------------------------------------------------------------------ */

AEAD_TEST(tls_hs_tls12_client)
{
    static const uint8_t body[8] = { 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u };
    aead_tls_handshake hs;
    aead_tls_hs_keys keys;
    uint8_t out[128];
    uint8_t msg[64];
    uint8_t sec[64];
    size_t out_len = 0;
    size_t msg_len = 0;
    size_t sec_len = 0;

    memset(&keys, 0, sizeof(keys));
    keys.premaster_secret = sp5_premaster;
    keys.premaster_secret_len = sizeof(sp5_premaster);
    keys.client_random = sp5_cr;
    keys.server_random = sp5_sr;

    AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_CLIENT,
                                       AEAD_TLS_VERSION_TLS1_2,
                                       AEAD_DIGEST_SHA256, NULL, &keys)
               == AEAD_OK);

    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_CLIENT_HELLO, body,
                    sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_SERVER_HELLO, body,
                    sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_CERTIFICATE, body,
                    sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_SERVER_KEY_EXCHANGE, body,
                    sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_SERVER_HELLO_DONE, body,
                    sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);

    /* ClientKeyExchange triggers the master-secret derivation. */
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_CLIENT_KEY_EXCHANGE, body,
                    sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_WRITE);
    AEAD_CHECK_EQ_U64(out_len, 1u);
    AEAD_CHECK_EQ_U64(out[0], 0x01u);   /* ChangeCipherSpec */

    AEAD_CHECK(aead_tls_handshake_secret(&hs, AEAD_TLS_HS_MILESTONE_HANDSHAKE,
                                         sec, sizeof(sec), &sec_len)
               == AEAD_OK);
    AEAD_CHECK_EQ_U64(sec_len, 48u);
    AEAD_CHECK_EQ_MEM(sec, sp5_master256, 48u);

    AEAD_CHECK(step(&hs, NULL, 0u, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_WRITE);
    AEAD_CHECK_EQ_U64(out_len, 4u + 12u);
    AEAD_CHECK_EQ_U64(out[0], AEAD_TLS_HS_MSG_FINISHED);
    /* Feed the client Finished back; then the server Finished completes. */
    AEAD_CHECK(step(&hs, out, out_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_FINISHED, out + 4u, 12u);
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_DONE);
    AEAD_CHECK(aead_tls_handshake_state(&hs) == AEAD_TLS_HS_STATE_CONNECTED);
    aead_tls_handshake_clear(&hs);
}

/* ------------------------------------------------------------------ */
/* Ordering, CCS, alert                                               */
/* ------------------------------------------------------------------ */

AEAD_TEST(tls_hs_ordering)
{
    aead_tls_handshake hs;
    uint8_t out[128];
    size_t out_len = 0;

    AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_CLIENT,
                                       AEAD_TLS_VERSION_TLS1_3,
                                       AEAD_DIGEST_SHA256, NULL, NULL)
               == AEAD_OK);

    /* ServerHello before ClientHello is out of order. */
    AEAD_CHECK(step(&hs, rfc8448_serverhello, sizeof(rfc8448_serverhello), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_ERROR);

    AEAD_CHECK(step(&hs, rfc8448_clienthello, sizeof(rfc8448_clienthello), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    /* Certificate before ServerHello is out of order (EE is required). */
    AEAD_CHECK(step(&hs, rfc8448_certificate, sizeof(rfc8448_certificate), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_ERROR);
    AEAD_CHECK(step(&hs, rfc8448_serverhello, sizeof(rfc8448_serverhello), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    /* Skipping the required EncryptedExtensions is rejected. */
    AEAD_CHECK(step(&hs, rfc8448_finished, sizeof(rfc8448_finished), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_ERROR);
    /* A CertificateVerify without a Certificate is rejected. */
    AEAD_CHECK(step(&hs, rfc8448_encryptedextensions,
                    sizeof(rfc8448_encryptedextensions), out, sizeof(out),
                    &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_certificateverify,
                    sizeof(rfc8448_certificateverify), out, sizeof(out),
                    &out_len) == AEAD_TLS_HS_ERROR);
    AEAD_CHECK(step(&hs, rfc8448_certificate, sizeof(rfc8448_certificate), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_certificateverify,
                    sizeof(rfc8448_certificateverify), out, sizeof(out),
                    &out_len) == AEAD_TLS_HS_WANT_READ);

    /* A fatal alert fails the handshake. */
    AEAD_CHECK(aead_tls_handshake_alert(&hs, 2u, 40u) == AEAD_OK);
    AEAD_CHECK(aead_tls_handshake_state(&hs) == AEAD_TLS_HS_STATE_FAILED);
    AEAD_CHECK(step(&hs, NULL, 0u, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_ERROR);
    aead_tls_handshake_clear(&hs);
}

AEAD_TEST(tls_hs_contract)
{
    aead_tls_handshake hs;
    uint8_t out[128];
    size_t out_len = 0;
    uint8_t thash[32];

    AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_CLIENT, 0x0302u,
                                       AEAD_DIGEST_SHA256, NULL, NULL)
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_CLIENT,
                                       AEAD_TLS_VERSION_TLS1_3,
                                       AEAD_DIGEST_SHAKE128, NULL, NULL)
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_CLIENT,
                                       AEAD_TLS_VERSION_TLS1_3,
                                       AEAD_DIGEST_SHA256, NULL, NULL)
               == AEAD_OK);
    /* A truncated message is an error. */
    AEAD_CHECK(step(&hs, rfc8448_clienthello, 3u, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_ERROR);
    /* A malformed length is an error. */
    AEAD_CHECK(step(&hs, rfc8448_clienthello, 2u, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_ERROR);
    /* Transcript hash before any message is the hash of the empty string. */
    AEAD_CHECK(aead_tls_handshake_transcript_hash(&hs, thash, sizeof(thash),
                                                  NULL) == AEAD_OK);
    expect_hex("empty transcript hash", thash, sizeof(thash),
               "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");

    aead_tls_handshake_clear(&hs);
    AEAD_CHECK(aead_tls_handshake_transcript_hash(&hs, thash, sizeof(thash),
                                                  NULL) == AEAD_ERR_CTX_CORRUPT);
    AEAD_CHECK(aead_tls_handshake_state(&hs) == AEAD_TLS_HS_STATE_FAILED);
}

/* ------------------------------------------------------------------ */
/* F1: a TLS 1.2 server emits its ChangeCipherSpec only in response to  */
/* the client's ChangeCipherSpec+Finished (RFC 5246 s.7.3), never right */
/* after ServerHelloDone.                                              */
/* ------------------------------------------------------------------ */

AEAD_TEST(tls_hs_tls12_server_ccs_after_client_finished)
{
    static const uint8_t body[8] = { 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u };
    aead_tls_handshake hs;
    aead_tls_hs_keys keys;
    uint8_t out[128];
    uint8_t msg[64];
    uint8_t cfin[16];
    size_t out_len = 0;
    size_t msg_len = 0;

    memset(&keys, 0, sizeof(keys));
    keys.premaster_secret = sp5_premaster;
    keys.premaster_secret_len = sizeof(sp5_premaster);
    keys.client_random = sp5_cr;
    keys.server_random = sp5_sr;

    AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_SERVER,
                                       AEAD_TLS_VERSION_TLS1_2,
                                       AEAD_DIGEST_SHA256, NULL, &keys)
               == AEAD_OK);

    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_CLIENT_HELLO, body,
                    sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_SERVER_HELLO, body,
                    sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_CERTIFICATE, body,
                    sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_SERVER_KEY_EXCHANGE, body,
                    sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_SERVER_HELLO_DONE, body,
                    sizeof(body));
    /* The server must WAIT for the client; it must NOT emit its own CCS yet. */
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);

    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_CLIENT_KEY_EXCHANGE, body,
                    sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);

    /* Recording the peer's CCS must not suppress the server's own CCS. */
    AEAD_CHECK(aead_tls_handshake_change_cipher_spec(&hs) == AEAD_OK);
    AEAD_CHECK(step(&hs, NULL, 0u, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);

    /* The client Finished unlocks the server's CCS + Finished. */
    AEAD_CHECK(aead_tls_handshake_finished(&hs, 1, cfin, sizeof(cfin))
               == AEAD_OK);
    AEAD_CHECK(step(&hs, cfin, sizeof(cfin), out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_WRITE);
    AEAD_CHECK_EQ_U64(out_len, 1u);
    AEAD_CHECK_EQ_U64(out[0], 0x01u);

    AEAD_CHECK(step(&hs, NULL, 0u, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_WRITE);
    AEAD_CHECK_EQ_U64(out_len, 4u + 12u);
    AEAD_CHECK_EQ_U64(out[0], AEAD_TLS_HS_MSG_FINISHED);

    AEAD_CHECK(step(&hs, out, out_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_DONE);
    AEAD_CHECK(aead_tls_handshake_state(&hs) == AEAD_TLS_HS_STATE_CONNECTED);
    aead_tls_handshake_clear(&hs);
}

/* ------------------------------------------------------------------ */
/* F2: verify_finished must enforce the expected verify_data length     */
/* (HashLen for TLS 1.3, 12 bytes for TLS 1.2), and the FSM must not    */
/* accept a Finished message whose body length is wrong.                */
/* ------------------------------------------------------------------ */

AEAD_TEST(tls_hs_verify_finished_length)
{
    static const uint8_t shared[32] = {
        0x8b, 0xd4, 0x05, 0x4f, 0xb5, 0x5b, 0x9d, 0x63, 0xfd, 0xfb, 0xac,
        0xf9, 0xf0, 0x4b, 0x9f, 0x0d, 0x35, 0xe6, 0xd6, 0x3f, 0x53, 0x75,
        0x63, 0xef, 0xd4, 0x62, 0x72, 0x90, 0x0f, 0x89, 0x49, 0x2d
    };
    aead_tls_handshake hs;
    aead_tls_hs_keys keys;
    uint8_t out[128];
    uint8_t expect[64];
    uint8_t trunc[8];
    size_t out_len = 0;
    size_t trunc_len = 0;
    size_t msg_len = 0;

    memset(&keys, 0, sizeof(keys));
    keys.ecdhe_shared = shared;
    keys.ecdhe_shared_len = sizeof(shared);

    AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_CLIENT,
                                       AEAD_TLS_VERSION_TLS1_3,
                                       AEAD_DIGEST_SHA256, NULL, &keys)
               == AEAD_OK);
    AEAD_CHECK(step(&hs, rfc8448_clienthello, sizeof(rfc8448_clienthello), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_serverhello, sizeof(rfc8448_serverhello), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_encryptedextensions,
                    sizeof(rfc8448_encryptedextensions), out, sizeof(out),
                    &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_certificate, sizeof(rfc8448_certificate), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_certificateverify,
                    sizeof(rfc8448_certificateverify), out, sizeof(out),
                    &out_len) == AEAD_TLS_HS_WANT_READ);

    /* The server Finished carries a 32-byte verify_data. */
    AEAD_CHECK(aead_tls_handshake_finished(&hs, 0, expect, sizeof(expect))
               == AEAD_OK);
    AEAD_CHECK(aead_tls_handshake_verify_finished(&hs, 0, expect + 4u, 32u)
               == AEAD_OK);
    /* Truncation and over-long input must be rejected, never silently
     * accepted just because the leading bytes happen to match. */
    AEAD_CHECK(aead_tls_handshake_verify_finished(&hs, 0, expect + 4u, 1u)
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_tls_handshake_verify_finished(&hs, 0, expect + 4u, 31u)
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_tls_handshake_verify_finished(&hs, 0, expect + 4u, 33u)
               == AEAD_ERR_INVALID_ARG);

    /* A Finished message with a truncated body must not enter the
     * transcript. */
    trunc_len = mkmsg(trunc, sizeof(trunc), AEAD_TLS_HS_MSG_FINISHED,
                      expect + 4u, 1u);
    AEAD_CHECK(step(&hs, trunc, trunc_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_ERROR);
    aead_tls_handshake_clear(&hs);

    /* TLS 1.2 verify_data is exactly 12 bytes (RFC 5246 s.7.4.9). */
    {
        static const uint8_t body[8] = { 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u };
        uint8_t cfin[16];
        uint8_t msg[64];

        memset(&keys, 0, sizeof(keys));
        keys.premaster_secret = sp5_premaster;
        keys.premaster_secret_len = sizeof(sp5_premaster);
        keys.client_random = sp5_cr;
        keys.server_random = sp5_sr;

        AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_CLIENT,
                                           AEAD_TLS_VERSION_TLS1_2,
                                           AEAD_DIGEST_SHA256, NULL, &keys)
                   == AEAD_OK);
        msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_CLIENT_HELLO, body,
                        sizeof(body));
        AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
                   == AEAD_TLS_HS_WANT_READ);
        msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_SERVER_HELLO, body,
                        sizeof(body));
        AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
                   == AEAD_TLS_HS_WANT_READ);
        msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_CERTIFICATE, body,
                        sizeof(body));
        AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
                   == AEAD_TLS_HS_WANT_READ);
        msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_SERVER_KEY_EXCHANGE,
                        body, sizeof(body));
        AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
                   == AEAD_TLS_HS_WANT_READ);
        msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_SERVER_HELLO_DONE,
                        body, sizeof(body));
        AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
                   == AEAD_TLS_HS_WANT_READ);
        msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_CLIENT_KEY_EXCHANGE,
                        body, sizeof(body));
        AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
                   == AEAD_TLS_HS_WANT_WRITE);

        AEAD_CHECK(aead_tls_handshake_finished(&hs, 1, cfin, sizeof(cfin))
                   == AEAD_OK);
        AEAD_CHECK(aead_tls_handshake_verify_finished(&hs, 1, cfin + 4u, 12u)
                   == AEAD_OK);
        AEAD_CHECK(aead_tls_handshake_verify_finished(&hs, 1, cfin + 4u, 11u)
                   == AEAD_ERR_INVALID_ARG);
        AEAD_CHECK(aead_tls_handshake_verify_finished(&hs, 1, cfin + 4u, 32u)
                   == AEAD_ERR_INVALID_ARG);
        aead_tls_handshake_clear(&hs);
    }
}

/* ------------------------------------------------------------------ */
/* F5: oversized key inputs must be rejected, not silently truncated.   */
/* ------------------------------------------------------------------ */

AEAD_TEST(tls_hs_init_length_reject)
{
    static const uint8_t big_shared[AEAD_TLS_HS_SECRET_MAX + 1u] = { 0u };
    static const uint8_t big_premaster[49] = { 0u };
    aead_tls_handshake hs;
    aead_tls_hs_keys keys;

    memset(&keys, 0, sizeof(keys));
    keys.ecdhe_shared = big_shared;
    keys.ecdhe_shared_len = sizeof(big_shared);
    AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_CLIENT,
                                       AEAD_TLS_VERSION_TLS1_3,
                                       AEAD_DIGEST_SHA256, NULL, &keys)
               == AEAD_ERR_INVALID_ARG);

    memset(&keys, 0, sizeof(keys));
    keys.premaster_secret = big_premaster;
    keys.premaster_secret_len = sizeof(big_premaster);
    AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_CLIENT,
                                       AEAD_TLS_VERSION_TLS1_2,
                                       AEAD_DIGEST_SHA256, NULL, &keys)
               == AEAD_ERR_INVALID_ARG);

    /* Exactly the maximum is accepted. */
    memset(&keys, 0, sizeof(keys));
    keys.ecdhe_shared = big_shared;
    keys.ecdhe_shared_len = AEAD_TLS_HS_SECRET_MAX;
    AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_CLIENT,
                                       AEAD_TLS_VERSION_TLS1_3,
                                       AEAD_DIGEST_SHA256, NULL, &keys)
               == AEAD_OK);
    aead_tls_handshake_clear(&hs);

    memset(&keys, 0, sizeof(keys));
    keys.premaster_secret = big_premaster;
    keys.premaster_secret_len = 48u;
    AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_CLIENT,
                                       AEAD_TLS_VERSION_TLS1_2,
                                       AEAD_DIGEST_SHA256, NULL, &keys)
               == AEAD_OK);
    aead_tls_handshake_clear(&hs);
}

/* ------------------------------------------------------------------ */
/* F6: the APPLICATION secret is role-dependent (c_ap client, s_ap      */
/* server); RFC 8448 s.3 values.                                        */
/* ------------------------------------------------------------------ */

AEAD_TEST(tls_hs_secret_role)
{
    static const uint8_t shared[32] = {
        0x8b, 0xd4, 0x05, 0x4f, 0xb5, 0x5b, 0x9d, 0x63, 0xfd, 0xfb, 0xac,
        0xf9, 0xf0, 0x4b, 0x9f, 0x0d, 0x35, 0xe6, 0xd6, 0x3f, 0x53, 0x75,
        0x63, 0xef, 0xd4, 0x62, 0x72, 0x90, 0x0f, 0x89, 0x49, 0x2d
    };
    aead_tls_handshake c;
    aead_tls_handshake s;
    aead_tls_hs_keys keys;
    uint8_t out[128];
    uint8_t sec[64];
    size_t out_len = 0;
    size_t sec_len = 0;

    memset(&keys, 0, sizeof(keys));
    keys.ecdhe_shared = shared;
    keys.ecdhe_shared_len = sizeof(shared);

    /* Client: after the server Finished the APPLICATION secret is c_ap. */
    AEAD_CHECK(aead_tls_handshake_init(&c, AEAD_TLS_HS_CLIENT,
                                       AEAD_TLS_VERSION_TLS1_3,
                                       AEAD_DIGEST_SHA256, NULL, &keys)
               == AEAD_OK);
    AEAD_CHECK(step(&c, rfc8448_clienthello, sizeof(rfc8448_clienthello), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&c, rfc8448_serverhello, sizeof(rfc8448_serverhello), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&c, rfc8448_encryptedextensions,
                    sizeof(rfc8448_encryptedextensions), out, sizeof(out),
                    &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&c, rfc8448_certificate, sizeof(rfc8448_certificate), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&c, rfc8448_certificateverify,
                    sizeof(rfc8448_certificateverify), out, sizeof(out),
                    &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&c, rfc8448_finished, sizeof(rfc8448_finished), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_WRITE);
    AEAD_CHECK(aead_tls_handshake_secret(&c, AEAD_TLS_HS_MILESTONE_APPLICATION,
                                         sec, sizeof(sec), &sec_len)
               == AEAD_OK);
    expect_hex("client application secret", sec, sec_len,
               "9e40646ce79a7f9dc05af8889bce6552875afa0b06df0087f792ebb7c17504a5");
    aead_tls_handshake_clear(&c);

    /* Server: after its own Finished the APPLICATION secret is s_ap. */
    AEAD_CHECK(aead_tls_handshake_init(&s, AEAD_TLS_HS_SERVER,
                                       AEAD_TLS_VERSION_TLS1_3,
                                       AEAD_DIGEST_SHA256, NULL, &keys)
               == AEAD_OK);
    AEAD_CHECK(step(&s, rfc8448_clienthello, sizeof(rfc8448_clienthello), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&s, rfc8448_serverhello, sizeof(rfc8448_serverhello), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&s, rfc8448_encryptedextensions,
                    sizeof(rfc8448_encryptedextensions), out, sizeof(out),
                    &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&s, rfc8448_certificate, sizeof(rfc8448_certificate), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&s, rfc8448_certificateverify,
                    sizeof(rfc8448_certificateverify), out, sizeof(out),
                    &out_len) == AEAD_TLS_HS_WANT_WRITE);
    AEAD_CHECK(step(&s, out, out_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(aead_tls_handshake_secret(&s, AEAD_TLS_HS_MILESTONE_APPLICATION,
                                         sec, sizeof(sec), &sec_len)
               == AEAD_OK);
    expect_hex("server application secret", sec, sec_len,
               "a11af9f05531f856ad47116b45a950328204b4f44bfb6b3a4b4f1f3fcb631643");
    aead_tls_handshake_clear(&s);
}

/* ------------------------------------------------------------------ */
/* F8: RFC 8448 section 4 (Resumed 0-RTT) early secret, and the         */
/* EndOfEarlyData slot is accepted.                                     */
/* ------------------------------------------------------------------ */

AEAD_TEST(tls_hs_early_secret_rfc8448_0rtt)
{
    static const uint8_t psk[32] = {
        0x4e, 0xcd, 0x0e, 0xb6, 0xec, 0x3b, 0x4d, 0x87, 0xf5, 0xd6, 0x02,
        0x8f, 0x92, 0x2c, 0xa4, 0xc5, 0x85, 0x1a, 0x27, 0x7f, 0xd4, 0x13,
        0x11, 0xc9, 0xe6, 0x2d, 0x2c, 0x94, 0x92, 0xe1, 0xc4, 0xf3
    };
    aead_tls_handshake hs;
    aead_tls_hs_keys keys;
    uint8_t sec[64];
    size_t sec_len = 0;

    memset(&keys, 0, sizeof(keys));
    keys.psk = psk;
    keys.psk_len = sizeof(psk);
    AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_CLIENT,
                                       AEAD_TLS_VERSION_TLS1_3,
                                       AEAD_DIGEST_SHA256, NULL, &keys)
               == AEAD_OK);
    AEAD_CHECK((aead_tls_handshake_milestones(&hs)
                & AEAD_TLS_HS_MILESTONE_EARLY) != 0u);
    AEAD_CHECK(aead_tls_handshake_secret(&hs, AEAD_TLS_HS_MILESTONE_EARLY, sec,
                                         sizeof(sec), &sec_len)
               == AEAD_OK);
    expect_hex("RFC 8448 s.4 early secret", sec, sec_len,
               "9b2188e9b2fc6d64d71dc329900e20bb41915000f678aa839cbb797cb7d8332c");
    aead_tls_handshake_clear(&hs);

    /* EndOfEarlyData (the 0-RTT marker) is an accepted optional message. */
    {
        static const uint8_t shared[32] = {
            0x8b, 0xd4, 0x05, 0x4f, 0xb5, 0x5b, 0x9d, 0x63, 0xfd, 0xfb, 0xac,
            0xf9, 0xf0, 0x4b, 0x9f, 0x0d, 0x35, 0xe6, 0xd6, 0x3f, 0x53, 0x75,
            0x63, 0xef, 0xd4, 0x62, 0x72, 0x90, 0x0f, 0x89, 0x49, 0x2d
        };
        uint8_t out[128];
        uint8_t msg[8];
        size_t out_len = 0;
        size_t msg_len = 0;

        memset(&keys, 0, sizeof(keys));
        keys.ecdhe_shared = shared;
        keys.ecdhe_shared_len = sizeof(shared);
        AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_CLIENT,
                                           AEAD_TLS_VERSION_TLS1_3,
                                           AEAD_DIGEST_SHA256, NULL, &keys)
                   == AEAD_OK);
        AEAD_CHECK(step(&hs, rfc8448_clienthello, sizeof(rfc8448_clienthello),
                        out, sizeof(out), &out_len)
                   == AEAD_TLS_HS_WANT_READ);
        AEAD_CHECK(step(&hs, rfc8448_serverhello, sizeof(rfc8448_serverhello),
                        out, sizeof(out), &out_len)
                   == AEAD_TLS_HS_WANT_READ);
        AEAD_CHECK(step(&hs, rfc8448_encryptedextensions,
                        sizeof(rfc8448_encryptedextensions), out, sizeof(out),
                        &out_len) == AEAD_TLS_HS_WANT_READ);
        AEAD_CHECK(step(&hs, rfc8448_certificate, sizeof(rfc8448_certificate),
                        out, sizeof(out), &out_len)
                   == AEAD_TLS_HS_WANT_READ);
        AEAD_CHECK(step(&hs, rfc8448_certificateverify,
                        sizeof(rfc8448_certificateverify), out, sizeof(out),
                        &out_len) == AEAD_TLS_HS_WANT_READ);
        AEAD_CHECK(step(&hs, rfc8448_finished, sizeof(rfc8448_finished), out,
                        sizeof(out), &out_len) == AEAD_TLS_HS_WANT_WRITE);
        msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_END_OF_EARLY_DATA,
                        NULL, 0u);
        AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
                   == AEAD_TLS_HS_WANT_READ);
        aead_tls_handshake_clear(&hs);
    }
}

/* ------------------------------------------------------------------ */
/* F10: an output buffer too small for the pending message must be      */
/* reported as an error, never silently swallowed as WANT_READ.        */
/* ------------------------------------------------------------------ */

AEAD_TEST(tls_hs_out_cap_error)
{
    static const uint8_t body[8] = { 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u };
    aead_tls_handshake hs;
    aead_tls_hs_keys keys;
    uint8_t out[128];
    uint8_t msg[64];
    size_t out_len = 0;
    size_t msg_len = 0;

    /* TLS 1.2 client: ClientKeyExchange makes a 1-byte ChangeCipherSpec
     * pending; a zero-capacity buffer must not swallow it. */
    memset(&keys, 0, sizeof(keys));
    keys.premaster_secret = sp5_premaster;
    keys.premaster_secret_len = sizeof(sp5_premaster);
    keys.client_random = sp5_cr;
    keys.server_random = sp5_sr;
    AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_CLIENT,
                                       AEAD_TLS_VERSION_TLS1_2,
                                       AEAD_DIGEST_SHA256, NULL, &keys)
               == AEAD_OK);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_CLIENT_HELLO, body,
                    sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_SERVER_HELLO, body,
                    sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_CERTIFICATE, body,
                    sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_SERVER_KEY_EXCHANGE, body,
                    sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_SERVER_HELLO_DONE, body,
                    sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_CLIENT_KEY_EXCHANGE, body,
                    sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, 0u, &out_len)
               == AEAD_TLS_HS_ERROR);
    /* The CCS is still owed and can be produced once the buffer is big
     * enough again. */
    AEAD_CHECK(step(&hs, NULL, 0u, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_WRITE);
    AEAD_CHECK_EQ_U64(out_len, 1u);
    AEAD_CHECK_EQ_U64(out[0], 0x01u);
    aead_tls_handshake_clear(&hs);

    /* TLS 1.3 client: a 4-byte buffer cannot hold the 36-byte Finished. */
    {
        static const uint8_t shared[32] = {
            0x8b, 0xd4, 0x05, 0x4f, 0xb5, 0x5b, 0x9d, 0x63, 0xfd, 0xfb, 0xac,
            0xf9, 0xf0, 0x4b, 0x9f, 0x0d, 0x35, 0xe6, 0xd6, 0x3f, 0x53, 0x75,
            0x63, 0xef, 0xd4, 0x62, 0x72, 0x90, 0x0f, 0x89, 0x49, 0x2d
        };
        memset(&keys, 0, sizeof(keys));
        keys.ecdhe_shared = shared;
        keys.ecdhe_shared_len = sizeof(shared);
        AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_CLIENT,
                                           AEAD_TLS_VERSION_TLS1_3,
                                           AEAD_DIGEST_SHA256, NULL, &keys)
                   == AEAD_OK);
        AEAD_CHECK(step(&hs, rfc8448_clienthello, sizeof(rfc8448_clienthello),
                        out, sizeof(out), &out_len)
                   == AEAD_TLS_HS_WANT_READ);
        AEAD_CHECK(step(&hs, rfc8448_serverhello, sizeof(rfc8448_serverhello),
                        out, sizeof(out), &out_len)
                   == AEAD_TLS_HS_WANT_READ);
        AEAD_CHECK(step(&hs, rfc8448_encryptedextensions,
                        sizeof(rfc8448_encryptedextensions), out, sizeof(out),
                        &out_len) == AEAD_TLS_HS_WANT_READ);
        AEAD_CHECK(step(&hs, rfc8448_certificate, sizeof(rfc8448_certificate),
                        out, sizeof(out), &out_len)
                   == AEAD_TLS_HS_WANT_READ);
        AEAD_CHECK(step(&hs, rfc8448_certificateverify,
                        sizeof(rfc8448_certificateverify), out, sizeof(out),
                        &out_len) == AEAD_TLS_HS_WANT_READ);
        /* Feeding the server Finished makes the 36-byte client Finished due;
         * a 4-byte buffer must not swallow it. */
        AEAD_CHECK(step(&hs, rfc8448_finished, sizeof(rfc8448_finished), out,
                        4u, &out_len) == AEAD_TLS_HS_ERROR);
        /* The Finished can still be produced with a full buffer. */
        AEAD_CHECK(step(&hs, NULL, 0u, out, sizeof(out), &out_len)
                   == AEAD_TLS_HS_WANT_WRITE);
        AEAD_CHECK_EQ_U64(out_len, 4u + 32u);
        aead_tls_handshake_clear(&hs);
    }
}

/* ------------------------------------------------------------------ */
/* F11: after a fatal alert the FSM must not keep exposing derived      */
/* keys through secret().                                              */
/* ------------------------------------------------------------------ */

AEAD_TEST(tls_hs_secret_after_fatal)
{
    static const uint8_t shared[32] = {
        0x8b, 0xd4, 0x05, 0x4f, 0xb5, 0x5b, 0x9d, 0x63, 0xfd, 0xfb, 0xac,
        0xf9, 0xf0, 0x4b, 0x9f, 0x0d, 0x35, 0xe6, 0xd6, 0x3f, 0x53, 0x75,
        0x63, 0xef, 0xd4, 0x62, 0x72, 0x90, 0x0f, 0x89, 0x49, 0x2d
    };
    aead_tls_handshake hs;
    aead_tls_hs_keys keys;
    uint8_t out[128];
    uint8_t sec[64];
    size_t out_len = 0;
    size_t sec_len = 0;

    memset(&keys, 0, sizeof(keys));
    keys.ecdhe_shared = shared;
    keys.ecdhe_shared_len = sizeof(shared);
    AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_CLIENT,
                                       AEAD_TLS_VERSION_TLS1_3,
                                       AEAD_DIGEST_SHA256, NULL, &keys)
               == AEAD_OK);
    AEAD_CHECK(step(&hs, rfc8448_clienthello, sizeof(rfc8448_clienthello), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_serverhello, sizeof(rfc8448_serverhello), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_encryptedextensions,
                    sizeof(rfc8448_encryptedextensions), out, sizeof(out),
                    &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_certificate, sizeof(rfc8448_certificate), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_certificateverify,
                    sizeof(rfc8448_certificateverify), out, sizeof(out),
                    &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_finished, sizeof(rfc8448_finished), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_WRITE);
    AEAD_CHECK(aead_tls_handshake_secret(&hs, AEAD_TLS_HS_MILESTONE_APPLICATION,
                                         sec, sizeof(sec), &sec_len)
               == AEAD_OK);

    AEAD_CHECK(aead_tls_handshake_alert(&hs, 2u, 40u) == AEAD_OK);
    AEAD_CHECK(aead_tls_handshake_state(&hs) == AEAD_TLS_HS_STATE_FAILED);
    AEAD_CHECK(aead_tls_handshake_secret(&hs, AEAD_TLS_HS_MILESTONE_APPLICATION,
                                         sec, sizeof(sec), &sec_len)
               == AEAD_ERR_STATE);
    aead_tls_handshake_clear(&hs);
}

/* ------------------------------------------------------------------ */
/* F6 (directional): the individual c_hs/s_hs/c_ap/s_ap traffic secrets  */
/* are exposed by milestone, byte-exact against RFC 8448 s.3.           */
/* ------------------------------------------------------------------ */

AEAD_TEST(tls_hs_directional_secrets)
{
    static const uint8_t shared[32] = {
        0x8b, 0xd4, 0x05, 0x4f, 0xb5, 0x5b, 0x9d, 0x63, 0xfd, 0xfb, 0xac,
        0xf9, 0xf0, 0x4b, 0x9f, 0x0d, 0x35, 0xe6, 0xd6, 0x3f, 0x53, 0x75,
        0x63, 0xef, 0xd4, 0x62, 0x72, 0x90, 0x0f, 0x89, 0x49, 0x2d
    };
    aead_tls_handshake hs;
    aead_tls_hs_keys keys;
    uint8_t out[128];
    uint8_t sec[64];
    size_t out_len = 0;
    size_t sec_len = 0;

    memset(&keys, 0, sizeof(keys));
    keys.ecdhe_shared = shared;
    keys.ecdhe_shared_len = sizeof(shared);
    AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_CLIENT,
                                       AEAD_TLS_VERSION_TLS1_3,
                                       AEAD_DIGEST_SHA256, NULL, &keys)
               == AEAD_OK);
    AEAD_CHECK(step(&hs, rfc8448_clienthello, sizeof(rfc8448_clienthello), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_serverhello, sizeof(rfc8448_serverhello), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(aead_tls_handshake_secret(&hs, AEAD_TLS_HS_MILESTONE_C_HS, sec,
                                         sizeof(sec), &sec_len) == AEAD_OK);
    expect_hex("RFC 8448 c hs traffic", sec, sec_len,
               "b3eddb126e067f35a780b3abf45e2d8f3b1a950738f52e9600746a0e27a55a21");
    AEAD_CHECK(aead_tls_handshake_secret(&hs, AEAD_TLS_HS_MILESTONE_S_HS, sec,
                                         sizeof(sec), &sec_len) == AEAD_OK);
    expect_hex("RFC 8448 s hs traffic", sec, sec_len,
               "b67b7d690cc16c4e75e54213cb2d37b4e9c912bcded9105d42befd59d391ad38");
    AEAD_CHECK(step(&hs, rfc8448_encryptedextensions,
                    sizeof(rfc8448_encryptedextensions), out, sizeof(out),
                    &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_certificate, sizeof(rfc8448_certificate), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_certificateverify,
                    sizeof(rfc8448_certificateverify), out, sizeof(out),
                    &out_len) == AEAD_TLS_HS_WANT_READ);
    AEAD_CHECK(step(&hs, rfc8448_finished, sizeof(rfc8448_finished), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_WRITE);
    AEAD_CHECK(aead_tls_handshake_secret(&hs, AEAD_TLS_HS_MILESTONE_C_AP, sec,
                                         sizeof(sec), &sec_len) == AEAD_OK);
    expect_hex("RFC 8448 c ap traffic", sec, sec_len,
               "9e40646ce79a7f9dc05af8889bce6552875afa0b06df0087f792ebb7c17504a5");
    AEAD_CHECK(aead_tls_handshake_secret(&hs, AEAD_TLS_HS_MILESTONE_S_AP, sec,
                                         sizeof(sec), &sec_len) == AEAD_OK);
    expect_hex("RFC 8448 s ap traffic", sec, sec_len,
               "a11af9f05531f856ad47116b45a950328204b4f44bfb6b3a4b4f1f3fcb631643");
    aead_tls_handshake_clear(&hs);
}

/* ------------------------------------------------------------------ */
/* F9: keys may be supplied after init() via set_keys().               */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/* F4: a synthetic message_hash (254) message must be rejected, not      */
/* accepted (slot_allows() only accepts message types <= 63).            */
/* ------------------------------------------------------------------ */

AEAD_TEST(tls_hs_message_hash_rejected)
{
    aead_tls_handshake hs;
    uint8_t out[128];
    uint8_t msg[8];
    size_t out_len = 0;
    size_t msg_len = 0;

    AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_CLIENT,
                                       AEAD_TLS_VERSION_TLS1_3,
                                       AEAD_DIGEST_SHA256, NULL, NULL)
               == AEAD_OK);
    AEAD_CHECK(step(&hs, rfc8448_clienthello, sizeof(rfc8448_clienthello), out,
                    sizeof(out), &out_len) == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), 254u, NULL, 0u);
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_ERROR);
    aead_tls_handshake_clear(&hs);
}

AEAD_TEST(tls_hs_set_keys)
{
    static const uint8_t psk[32] = {
        0x4e, 0xcd, 0x0e, 0xb6, 0xec, 0x3b, 0x4d, 0x87, 0xf5, 0xd6, 0x02,
        0x8f, 0x92, 0x2c, 0xa4, 0xc5, 0x85, 0x1a, 0x27, 0x7f, 0xd4, 0x13,
        0x11, 0xc9, 0xe6, 0x2d, 0x2c, 0x94, 0x92, 0xe1, 0xc4, 0xf3
    };
    aead_tls_handshake hs;
    aead_tls_hs_keys keys;
    uint8_t sec[64];
    size_t sec_len = 0;

    /* init() with no keys: no secret is available yet. */
    AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_CLIENT,
                                       AEAD_TLS_VERSION_TLS1_3,
                                       AEAD_DIGEST_SHA256, NULL, NULL)
               == AEAD_OK);
    AEAD_CHECK(aead_tls_handshake_secret(&hs, AEAD_TLS_HS_MILESTONE_EARLY, sec,
                                         sizeof(sec), &sec_len)
               == AEAD_ERR_STATE);

    memset(&keys, 0, sizeof(keys));
    keys.psk = psk;
    keys.psk_len = sizeof(psk);
    AEAD_CHECK(aead_tls_handshake_set_keys(&hs, &keys) == AEAD_OK);
    AEAD_CHECK(aead_tls_handshake_secret(&hs, AEAD_TLS_HS_MILESTONE_EARLY, sec,
                                         sizeof(sec), &sec_len) == AEAD_OK);
    expect_hex("RFC 8448 s.4 early secret (set_keys)", sec, sec_len,
               "9b2188e9b2fc6d64d71dc329900e20bb41915000f678aa839cbb797cb7d8332c");

    /* The same length limits as init() apply. */
    {
        static const uint8_t big[AEAD_TLS_HS_SECRET_MAX + 1u] = { 0u };

        memset(&keys, 0, sizeof(keys));
        keys.ecdhe_shared = big;
        keys.ecdhe_shared_len = sizeof(big);
        AEAD_CHECK(aead_tls_handshake_set_keys(&hs, &keys)
                   == AEAD_ERR_INVALID_ARG);
    }
    aead_tls_handshake_clear(&hs);
}
