# `aead_tls_handshake.h` — L2 handshake state machine (transport independent)

English | [简体中文](aead_tls_handshake.zh.md)

---

## Functions and constants

`aead_tls_handshake.h` is the L2 layer of the Boost.Asio integration
(`docs/superpowers/specs/2026-10-24-tls-async-design.md` §3.1). It is **pure
memory and transport independent**: it consumes received handshake messages and
emits the handshake messages it owns, and it reports the next required action as
an event. Fragmentation, framing and sockets belong to L3
(`aead::tls::stream`), never here.

The message ordering and the Transcript-Hash follow RFC 8446 §4.4.1 and
RFC 5246 §7.4.9; the Finished construction follows RFC 8446 §4.4.3 and
RFC 5246 §7.4.9; the key schedule follows RFC 8446 §7.1 and
RFC 5246 §6.3/§8.1. Every construction is byte-exact against **RFC 8448** and
against **OpenSSL 3.0.13**.

The state machine owns the messages it can compute (Finished and, for TLS 1.2,
ChangeCipherSpec). The caller owns the extension-bearing messages
(ClientHello, ServerHello, Certificate, ...) and feeds them through
`aead_tls_handshake_step()` so they enter the transcript.

---

## Message types

```c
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
```

`ChangeCipherSpec` (record content type 20) is deliberately absent: it is a
record-layer message and never enters the transcript.

---

## Events and state

```c
typedef enum aead_tls_hs_event {
    AEAD_TLS_HS_WANT_READ = 0,   /* need more bytes from the peer          */
    AEAD_TLS_HS_WANT_WRITE,      /* out[] holds a complete message to send */
    AEAD_TLS_HS_DONE,            /* handshake complete; use the record layer */
    AEAD_TLS_HS_ERROR            /* protocol violation                     */
} aead_tls_hs_event;

typedef enum aead_tls_hs_state { /* coarse phase, see the header for values */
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

#define AEAD_TLS_HS_MILESTONE_EARLY        0x01u
#define AEAD_TLS_HS_MILESTONE_HANDSHAKE    0x02u
#define AEAD_TLS_HS_MILESTONE_APPLICATION  0x04u
#define AEAD_TLS_HS_MILESTONE_COMPLETE     0x08u
```

---

## Context

```c
#define AEAD_TLS_HANDSHAKE_CTX_BYTES 1408u
#define AEAD_TLS_HANDSHAKE_CTX_ALIGN 64u

typedef struct aead_tls_handshake {
    AEAD_ALIGN(AEAD_TLS_HANDSHAKE_CTX_ALIGN)
        uint8_t opaque[AEAD_TLS_HANDSHAKE_CTX_BYTES];
} aead_tls_handshake;
```

1408 bytes = an 832-byte header (magic/version/role/slot/flags/milestones,
nine derived secrets of 64 bytes, the TLS 1.2 master secret, the ECDHE shared
secret, the pre-master secret and both randoms) plus a 512-byte transcript
digest context on a 64-byte boundary. A compile-time assertion keeps the
internal state inside this size.

---

## `aead_tls_handshake_init`

```c
aead_status aead_tls_handshake_init(aead_tls_handshake *hs,
                                    aead_tls_hs_role role,
                                    uint16_t version,
                                    aead_digest_alg alg,
                                    const aead_tls_suite_info *suite,
                                    const aead_tls_hs_keys *keys);
```

| Item | Description |
| --- | --- |
| Parameters | `role` — client or server; `version` — `AEAD_TLS_VERSION_TLS1_2`/`_TLS1_3`; `alg` — the negotiated hash; `suite` — registry row, may be `NULL`; `keys` — secrets, may be `NULL` |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG` (bad role/version/digest) |
| Effect | computes the TLS 1.3 early secret when a PSK is supplied |

`aead_tls_hs_keys` carries the secrets the schedule needs:

```c
typedef struct aead_tls_hs_keys {
    const uint8_t *ecdhe_shared;       size_t ecdhe_shared_len;
    const uint8_t *premaster_secret;   size_t premaster_secret_len;
    const uint8_t *psk;                size_t psk_len;
    const uint8_t *client_random;
    const uint8_t *server_random;
} aead_tls_hs_keys;
```

The inputs are **copied** into the context at init, so the caller may free them.

### `aead_tls_handshake_set_keys`

```c
aead_status aead_tls_handshake_set_keys(aead_tls_handshake *hs,
                                        const aead_tls_hs_keys *keys);
```

Supply (or replace) the raw key inputs after `aead_tls_handshake_init()` was
called with `keys == NULL`, and (re)derive the TLS 1.3 early secret. The same
length limits as `init()` apply. Intended for the "caller sets the secrets
later" path: **feed no handshake messages first**.

---

## `aead_tls_handshake_step`

```c
aead_tls_hs_event aead_tls_handshake_step(aead_tls_handshake *hs,
                                          const uint8_t *in, size_t in_len,
                                          uint8_t *out, size_t out_cap,
                                          size_t *out_len);
```

| Item | Description |
| --- | --- |
| `in`/`in_len` | zero or more **complete** handshake messages (4-byte header + body), sent by us or received from the peer. `NULL`/0 means "produce the next outbound message" |
| `out`/`out_cap` | receives a complete outbound handshake message when the return value is `AEAD_TLS_HS_WANT_WRITE` |
| Returns | `AEAD_TLS_HS_WANT_READ`, `_WANT_WRITE`, `_DONE`, `_ERROR` |

The function feeds every message (header included) into the Transcript-Hash,
advances the message-order state machine, runs the key schedule at each
milestone, and returns the next action. A message that is out of order is
`_ERROR`; optional messages (a Certificate when client authentication is not
requested, ServerKeyExchange for static RSA, CertificateRequest,
EndOfEarlyData, post-handshake NewSessionTicket/KeyUpdate) may be skipped.

---

## Finished / transcript / secrets

```c
aead_status aead_tls_handshake_finished(aead_tls_handshake *hs, int is_client,
                                        uint8_t *out, size_t out_len);
aead_status aead_tls_handshake_verify_finished(aead_tls_handshake *hs,
                                               int is_client,
                                               const uint8_t *verify_data,
                                               size_t verify_len);
aead_status aead_tls_handshake_transcript_hash(aead_tls_handshake *hs,
                                               uint8_t *out, size_t out_cap,
                                               size_t *out_len);
aead_status aead_tls_handshake_secret(const aead_tls_handshake *hs,
                                      unsigned milestone,
                                      uint8_t *out, size_t out_cap,
                                      size_t *out_len);
aead_status aead_tls_handshake_change_cipher_spec(aead_tls_handshake *hs);
aead_status aead_tls_handshake_alert(aead_tls_handshake *hs, uint8_t level,
                                     uint8_t description);
```

| Function | Description |
| --- | --- |
| `aead_tls_handshake_finished` | compute the verify_data (12 bytes TLS 1.2, HashLen TLS 1.3); the transcript must **not** yet include this Finished |
| `aead_tls_handshake_verify_finished` | constant-time compare of a received verify_data |
| `aead_tls_handshake_transcript_hash` | the running Transcript-Hash |
| `aead_tls_handshake_secret` | copy a derived secret (`AEAD_TLS_HS_MILESTONE_*`) |
| `aead_tls_handshake_change_cipher_spec` | record a CCS; it never enters the transcript |
| `aead_tls_handshake_alert` | a fatal alert (level 2) fails the handshake; a warning (level 1) closes it unless already complete |

```c
aead_tls_hs_state   aead_tls_handshake_state(const aead_tls_handshake *hs);
aead_tls_hs_role    aead_tls_handshake_role(const aead_tls_handshake *hs);
uint16_t            aead_tls_handshake_version(const aead_tls_handshake *hs);
unsigned            aead_tls_handshake_milestones(const aead_tls_handshake *hs);
void                aead_tls_handshake_clear(aead_tls_handshake *hs);
```

---

## See also

- [`aead_kdf.h`](aead_kdf.en.md) — PRF, key schedule, Finished, exporters
- [`aead_tls.h`](aead_tls.en.md) — cipher-suite registry and record layer
