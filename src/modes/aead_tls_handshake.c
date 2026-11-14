/*
 * aead_tls_handshake.c -- L2 handshake state machine (transport independent).
 *
 * See include/aead/aead_tls_handshake.h and
 * docs/superpowers/specs/2026-10-24-tls-async-design.md section 3.1.
 *
 * The state machine:
 *   - feeds every handshake message (header included) into the
 *     Transcript-Hash (RFC 8446 s.4.4.1 / RFC 5246 s.7.4.9),
 *   - enforces the RFC message order (optional slots may be skipped),
 *   - runs the key schedule at each milestone (RFC 8446 s.7.1,
 *     RFC 5246 s.6.3/s.8.1),
 *   - computes/verifies the Finished (RFC 8446 s.4.4.3, RFC 5246 s.7.4.9),
 *   - reports the next action as AEAD_TLS_HS_WANT_READ / _WANT_WRITE /
 *     _DONE / _ERROR.
 *
 * ChangeCipherSpec is a record-layer message and never enters the transcript.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead/aead_tls_handshake.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Private layout                                                      */
/* ------------------------------------------------------------------ */

#define TLS_HS_MAGIC 0x48534c54u   /* "TLSH" little-endian */

/*
 * Header, 832 bytes:
 *   fixed 32 | 9 secrets x 64 = 576 | TLS 1.2 master_secret 48 |
 *   ECDHE shared 64 | premaster 48 | client_random 32 | server_random 32
 * The transcript digest context sits at offset 896 (64-byte aligned).
 */
#define TLS_HS_OFF_DIGEST 896u
#define TLS_HS_HDR_BYTES  832u
#define TLS_HS_PREMASTER_BYTES 48u

typedef struct tls_hs_hdr {
    uint32_t magic;
    uint16_t version;
    uint8_t  role;
    uint8_t  alg;
    uint8_t  slot;
    uint8_t  seen_server_cert;
    uint8_t  seen_client_cert;
    uint8_t  ccs_sent;      /* own ChangeCipherSpec already emitted        */
    uint8_t  ccs_recv;      /* peer ChangeCipherSpec recorded by the caller */
    uint8_t  failed;
    uint8_t  closed;
    uint8_t  client_fin_sent;
    uint8_t  server_fin_sent;
    uint8_t  secret_len;
    uint8_t  premaster_len;
    uint8_t  reserved[12];
    uint32_t milestones;
    uint8_t  early[AEAD_TLS_HS_SECRET_MAX];
    uint8_t  handshake[AEAD_TLS_HS_SECRET_MAX];
    uint8_t  master[AEAD_TLS_HS_SECRET_MAX];
    uint8_t  c_hs[AEAD_TLS_HS_SECRET_MAX];
    uint8_t  s_hs[AEAD_TLS_HS_SECRET_MAX];
    uint8_t  c_ap[AEAD_TLS_HS_SECRET_MAX];
    uint8_t  s_ap[AEAD_TLS_HS_SECRET_MAX];
    uint8_t  c_fin[AEAD_TLS_HS_SECRET_MAX];
    uint8_t  s_fin[AEAD_TLS_HS_SECRET_MAX];
    uint8_t  master_secret[AEAD_TLS12_MASTER_SECRET_BYTES];
    uint8_t  shared[AEAD_TLS_HS_SECRET_MAX];
    uint8_t  premaster[TLS_HS_PREMASTER_BYTES];
    uint8_t  client_random[32];
    uint8_t  server_random[32];
} tls_hs_hdr;

AEAD_STATIC_ASSERT(sizeof(tls_hs_hdr) <= TLS_HS_OFF_DIGEST,
                   tls_hs_hdr_fits);
AEAD_STATIC_ASSERT(TLS_HS_OFF_DIGEST % AEAD_TLS_HANDSHAKE_CTX_ALIGN == 0,
                   tls_hs_digest_aligned);

typedef struct tls_hs_state {
    tls_hs_hdr      hdr;
    uint8_t         pad[TLS_HS_OFF_DIGEST - sizeof(tls_hs_hdr)];
    aead_digest_ctx transcript;
} tls_hs_state;

AEAD_STATIC_ASSERT(sizeof(tls_hs_state) <= AEAD_TLS_HANDSHAKE_CTX_BYTES,
                   tls_hs_state_fits);
AEAD_STATIC_ASSERT(offsetof(tls_hs_state, transcript) == TLS_HS_OFF_DIGEST,
                   tls_hs_transcript_is_896);

static tls_hs_state *hs_state(aead_tls_handshake *hs)
{
    return (tls_hs_state *)(void *)hs->opaque;
}

static const tls_hs_state *hs_state_c(const aead_tls_handshake *hs)
{
    return (const tls_hs_state *)(const void *)hs->opaque;
}

/* ------------------------------------------------------------------ */
/* Script tables                                                       */
/* ------------------------------------------------------------------ */

#define M(t) (1ull << (unsigned)(t))

typedef struct tls_hs_slot {
    uint64_t mask;
    uint8_t  optional;
    uint8_t  phase;      /* 0 init, 1 server flight, 2 client flight, 3 post */
    uint8_t  pad;
} tls_hs_slot;

static const tls_hs_slot tls13_script[] = {
    { M(AEAD_TLS_HS_MSG_CLIENT_HELLO),         0, 0, 0 },
    { M(AEAD_TLS_HS_MSG_SERVER_HELLO),         0, 0, 0 },
    { M(AEAD_TLS_HS_MSG_ENCRYPTED_EXTENSIONS), 0, 1, 0 },
    { M(AEAD_TLS_HS_MSG_CERTIFICATE),          1, 1, 0 },
    { M(AEAD_TLS_HS_MSG_CERTIFICATE_VERIFY),   1, 1, 0 },
    { M(AEAD_TLS_HS_MSG_FINISHED),             0, 1, 0 },
    { M(AEAD_TLS_HS_MSG_END_OF_EARLY_DATA),    1, 2, 0 },
    { M(AEAD_TLS_HS_MSG_CERTIFICATE),          1, 2, 0 },
    { M(AEAD_TLS_HS_MSG_CERTIFICATE_VERIFY),   1, 2, 0 },
    { M(AEAD_TLS_HS_MSG_FINISHED),             0, 2, 0 },
    { M(AEAD_TLS_HS_MSG_NEW_SESSION_TICKET)
      | M(AEAD_TLS_HS_MSG_KEY_UPDATE),         1, 3, 0 },
};
#define TLS13_SCRIPT_LEN (sizeof(tls13_script) / sizeof(tls13_script[0]))

static const tls_hs_slot tls12_script[] = {
    { M(AEAD_TLS_HS_MSG_CLIENT_HELLO),         0, 0, 0 },
    { M(AEAD_TLS_HS_MSG_SERVER_HELLO),         0, 0, 0 },
    { M(AEAD_TLS_HS_MSG_CERTIFICATE),          0, 1, 0 },
    { M(AEAD_TLS_HS_MSG_SERVER_KEY_EXCHANGE),  1, 1, 0 },
    { M(AEAD_TLS_HS_MSG_CERTIFICATE_REQUEST),  1, 1, 0 },
    { M(AEAD_TLS_HS_MSG_SERVER_HELLO_DONE),    0, 1, 0 },
    { M(AEAD_TLS_HS_MSG_CLIENT_KEY_EXCHANGE),  0, 2, 0 },
    { M(AEAD_TLS_HS_MSG_CERTIFICATE_VERIFY),   1, 2, 0 },
    { M(AEAD_TLS_HS_MSG_FINISHED),             0, 2, 0 },
    { M(AEAD_TLS_HS_MSG_FINISHED),             0, 1, 0 },
    { M(AEAD_TLS_HS_MSG_NEW_SESSION_TICKET),   1, 3, 0 },
};
#define TLS12_SCRIPT_LEN (sizeof(tls12_script) / sizeof(tls12_script[0]))

static const tls_hs_slot *script_for(uint16_t version, size_t *len)
{
    if (version == AEAD_TLS_VERSION_TLS1_3) {
        *len = TLS13_SCRIPT_LEN;
        return tls13_script;
    }
    if (version == AEAD_TLS_VERSION_TLS1_2) {
        *len = TLS12_SCRIPT_LEN;
        return tls12_script;
    }
    return NULL;
}

static int slot_allows(const tls_hs_slot *s, uint8_t type)
{
    return (type <= 63u) ? ((s->mask & M(type)) != 0ull) : 0;
}

static uint8_t slot_phase(const tls_hs_state *st)
{
    const tls_hs_slot *sc;
    size_t n;

    sc = script_for(st->hdr.version, &n);
    if (sc == NULL || st->hdr.slot >= n) {
        return 0u;
    }
    return sc[st->hdr.slot].phase;
}

/* ------------------------------------------------------------------ */
/* Transcript hash                                                     */
/* ------------------------------------------------------------------ */

static aead_status hs_transcript(const tls_hs_state *st, uint8_t *out,
                                 size_t out_cap, size_t *out_len)
{
    aead_digest_ctx tmp;
    aead_digest_alg alg;
    size_t hash_len;
    aead_status rc;

    alg = (aead_digest_alg)st->hdr.alg;
    hash_len = aead_digest_out_bytes(alg);
    if (hash_len == 0u || out_cap < hash_len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    memcpy(&tmp, &st->transcript, sizeof(tmp));
    rc = aead_digest_final(&tmp, out, out_cap, out_len);
    aead_digest_clear(&tmp);
    return rc;
}

/* ------------------------------------------------------------------ */
/* Key schedule                                                        */
/* ------------------------------------------------------------------ */

static aead_status hs_tls13_handshake_keys(tls_hs_state *st)
{
    uint8_t thash[AEAD_TLS_HS_SECRET_MAX];
    size_t thash_len = 0u;
    aead_status rc;

    rc = hs_transcript(st, thash, sizeof(thash), &thash_len);
    if (rc != AEAD_OK) {
        return rc;
    }
    rc = aead_tls13_handshake_secret((aead_digest_alg)st->hdr.alg,
                                     st->hdr.early, st->hdr.shared,
                                     st->hdr.secret_len, st->hdr.handshake);
    if (rc != AEAD_OK) {
        return rc;
    }
    rc = aead_tls13_derive_secret((aead_digest_alg)st->hdr.alg,
                                  st->hdr.handshake, st->hdr.secret_len,
                                  "c hs traffic", thash, thash_len,
                                  st->hdr.c_hs, st->hdr.secret_len);
    if (rc != AEAD_OK) {
        return rc;
    }
    rc = aead_tls13_derive_secret((aead_digest_alg)st->hdr.alg,
                                  st->hdr.handshake, st->hdr.secret_len,
                                  "s hs traffic", thash, thash_len,
                                  st->hdr.s_hs, st->hdr.secret_len);
    if (rc != AEAD_OK) {
        return rc;
    }
    rc = aead_tls13_finished_key((aead_digest_alg)st->hdr.alg, st->hdr.c_hs,
                                 st->hdr.secret_len, st->hdr.c_fin,
                                 st->hdr.secret_len);
    if (rc != AEAD_OK) {
        return rc;
    }
    rc = aead_tls13_finished_key((aead_digest_alg)st->hdr.alg, st->hdr.s_hs,
                                 st->hdr.secret_len, st->hdr.s_fin,
                                 st->hdr.secret_len);
    if (rc != AEAD_OK) {
        return rc;
    }
    st->hdr.milestones |= (AEAD_TLS_HS_MILESTONE_C_HS
                           | AEAD_TLS_HS_MILESTONE_S_HS);
    return AEAD_OK;
}

static aead_status hs_tls13_master_keys(tls_hs_state *st)
{
    uint8_t thash[AEAD_TLS_HS_SECRET_MAX];
    size_t thash_len = 0u;
    aead_status rc;

    rc = hs_transcript(st, thash, sizeof(thash), &thash_len);
    if (rc != AEAD_OK) {
        return rc;
    }
    rc = aead_tls13_master_secret((aead_digest_alg)st->hdr.alg,
                                  st->hdr.handshake, st->hdr.master);
    if (rc != AEAD_OK) {
        return rc;
    }
    rc = aead_tls13_derive_secret((aead_digest_alg)st->hdr.alg,
                                  st->hdr.master, st->hdr.secret_len,
                                  "c ap traffic", thash, thash_len,
                                  st->hdr.c_ap, st->hdr.secret_len);
    if (rc != AEAD_OK) {
        return rc;
    }
    rc = aead_tls13_derive_secret((aead_digest_alg)st->hdr.alg,
                                  st->hdr.master, st->hdr.secret_len,
                                  "s ap traffic", thash, thash_len,
                                  st->hdr.s_ap, st->hdr.secret_len);
    if (rc != AEAD_OK) {
        return rc;
    }
    st->hdr.milestones |= (AEAD_TLS_HS_MILESTONE_C_AP
                           | AEAD_TLS_HS_MILESTONE_S_AP);
    return AEAD_OK;
}

static aead_status hs_tls12_master(tls_hs_state *st)
{
    return aead_tls12_master_secret((aead_digest_alg)st->hdr.alg,
                                    st->hdr.premaster,
                                    st->hdr.premaster_len,
                                    st->hdr.client_random,
                                    st->hdr.server_random,
                                    st->hdr.master_secret);
}

/* ------------------------------------------------------------------ */
/* Advance                                                             */
/* ------------------------------------------------------------------ */

/* Run the key schedule for the milestone that `j` (the accepted slot) marks. */
static aead_status hs_milestone(tls_hs_state *st, size_t j, uint8_t type)
{
    aead_status rc = AEAD_OK;

    if (st->hdr.version == AEAD_TLS_VERSION_TLS1_3) {
        if (type == AEAD_TLS_HS_MSG_SERVER_HELLO && j == 1u) {
            rc = hs_tls13_handshake_keys(st);
            if (rc == AEAD_OK) {
                st->hdr.milestones |= AEAD_TLS_HS_MILESTONE_HANDSHAKE;
            }
        } else if (type == AEAD_TLS_HS_MSG_FINISHED && j == 5u) {
            rc = hs_tls13_master_keys(st);
            if (rc == AEAD_OK) {
                st->hdr.milestones |= AEAD_TLS_HS_MILESTONE_APPLICATION;
            }
        } else if (type == AEAD_TLS_HS_MSG_FINISHED && j == 9u) {
            st->hdr.milestones |= AEAD_TLS_HS_MILESTONE_COMPLETE;
        }
    } else {
        if (type == AEAD_TLS_HS_MSG_CLIENT_KEY_EXCHANGE && j == 6u) {
            rc = hs_tls12_master(st);
            if (rc == AEAD_OK) {
                st->hdr.milestones |= AEAD_TLS_HS_MILESTONE_HANDSHAKE;
            }
        } else if (type == AEAD_TLS_HS_MSG_FINISHED && j == 8u) {
            st->hdr.milestones |= AEAD_TLS_HS_MILESTONE_APPLICATION;
        } else if (type == AEAD_TLS_HS_MSG_FINISHED && j == 9u) {
            st->hdr.milestones |= AEAD_TLS_HS_MILESTONE_COMPLETE;
        }
    }
    return rc;
}

/* Feed one complete handshake message (header included) and advance. */
static aead_status hs_feed(tls_hs_state *st, const uint8_t *msg, size_t len)
{
    const tls_hs_slot *sc;
    size_t n;
    size_t j;
    uint8_t type;
    size_t body_len;
    aead_status rc;

    sc = script_for(st->hdr.version, &n);
    if (sc == NULL) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (len < 4u) {
        return AEAD_ERR_INVALID_ARG;
    }
    type = msg[0];
    body_len = ((size_t)msg[1] << 16) | ((size_t)msg[2] << 8) | (size_t)msg[3];
    if (body_len + 4u != len) {
        return AEAD_ERR_INVALID_ARG;
    }
    /* A Finished carries a fixed-length verify_data (HashLen for TLS 1.3,
     * 12 bytes for TLS 1.2).  A truncated body must not enter the
     * transcript. */
    if (type == AEAD_TLS_HS_MSG_FINISHED) {
        size_t want = (st->hdr.version == AEAD_TLS_VERSION_TLS1_3)
                          ? aead_digest_out_bytes((aead_digest_alg)st->hdr.alg)
                          : (size_t)AEAD_TLS12_VERIFY_DATA_BYTES;

        if (body_len != want) {
            return AEAD_ERR_INVALID_ARG;
        }
    }
    if (st->hdr.slot >= n) {
        return AEAD_ERR_STATE;
    }

    j = st->hdr.slot;
    while (j < n && !slot_allows(&sc[j], type)) {
        if (sc[j].optional == 0u) {
            return AEAD_ERR_STATE;
        }
        j++;
    }
    if (j >= n) {
        return AEAD_ERR_STATE;
    }
    if (type == AEAD_TLS_HS_MSG_CERTIFICATE_VERIFY) {
        if (sc[j].phase == 1u && st->hdr.seen_server_cert == 0u) {
            return AEAD_ERR_STATE;
        }
        if (sc[j].phase == 2u && st->hdr.seen_client_cert == 0u) {
            return AEAD_ERR_STATE;
        }
    }
    if (aead_digest_update(&st->transcript, msg, len) != AEAD_OK) {
        return AEAD_ERR_INTERNAL;
    }

    if (type == AEAD_TLS_HS_MSG_CERTIFICATE) {
        if (sc[j].phase == 1u) {
            st->hdr.seen_server_cert = 1u;
        } else if (sc[j].phase == 2u) {
            st->hdr.seen_client_cert = 1u;
        }
    }

    st->hdr.slot = (j + 1u < n) ? (uint8_t)(j + 1u) : (uint8_t)j;
    rc = hs_milestone(st, j, type);
    if (rc != AEAD_OK) {
        return rc;
    }
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* Finished construction                                               */
/* ------------------------------------------------------------------ */

static aead_status hs_build_finished(tls_hs_state *st, int is_client,
                                     uint8_t *out, size_t out_cap,
                                     size_t *out_len)
{
    uint8_t thash[AEAD_TLS_HS_SECRET_MAX];
    size_t thash_len = 0u;
    aead_status rc;

    rc = hs_transcript(st, thash, sizeof(thash), &thash_len);
    if (rc != AEAD_OK) {
        return rc;
    }
    if (st->hdr.version == AEAD_TLS_VERSION_TLS1_3) {
        const uint8_t *key = is_client ? st->hdr.c_fin : st->hdr.s_fin;
        size_t key_len = st->hdr.secret_len;
        uint8_t mac[AEAD_TLS_HS_SECRET_MAX];
        size_t mac_len = 0u;

        if (out_cap < 4u + key_len) {
            return AEAD_ERR_BUFFER_TOO_SMALL;
        }
        rc = aead_hmac((aead_digest_alg)st->hdr.alg, key, key_len, thash,
                       thash_len, mac, sizeof(mac), &mac_len);
        if (rc != AEAD_OK) {
            return rc;
        }
        out[0] = AEAD_TLS_HS_MSG_FINISHED;
        out[1] = (uint8_t)((mac_len >> 16) & 0xFFu);
        out[2] = (uint8_t)((mac_len >> 8) & 0xFFu);
        out[3] = (uint8_t)(mac_len & 0xFFu);
        memcpy(out + 4u, mac, mac_len);
        *out_len = 4u + mac_len;
        return AEAD_OK;
    }
    if (out_cap < 4u + AEAD_TLS12_VERIFY_DATA_BYTES) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    rc = aead_tls12_finished((aead_digest_alg)st->hdr.alg,
                             st->hdr.master_secret, is_client, thash,
                             thash_len, out + 4u);
    if (rc != AEAD_OK) {
        return rc;
    }
    out[0] = AEAD_TLS_HS_MSG_FINISHED;
    out[1] = 0u;
    out[2] = 0u;
    out[3] = AEAD_TLS12_VERIFY_DATA_BYTES;
    *out_len = 4u + AEAD_TLS12_VERIFY_DATA_BYTES;
    return AEAD_OK;
}

/* Required buffer size of a Finished message the FSM would emit. */
static size_t hs_finished_bytes(const tls_hs_state *st)
{
    return (st->hdr.version == AEAD_TLS_VERSION_TLS1_3)
               ? 4u + st->hdr.secret_len
               : 4u + (size_t)AEAD_TLS12_VERIFY_DATA_BYTES;
}

/* Produce the next outbound message the FSM owns.
 * Returns 0 = none, 1 = ChangeCipherSpec, 2 = Finished, or -1 when a message
 * is due but `out_cap` cannot hold it (or production failed): the caller must
 * be told, never left silently waiting. */
static int hs_next_out(tls_hs_state *st, uint8_t *out, size_t out_cap,
                       size_t *out_len)
{
    int client = (st->hdr.role == AEAD_TLS_HS_CLIENT);

    if (st->hdr.version == AEAD_TLS_VERSION_TLS1_3) {
        if (client && st->hdr.slot >= 6 && !st->hdr.client_fin_sent) {
            if (out_cap < hs_finished_bytes(st)) {
                return -1;
            }
            return hs_build_finished(st, 1, out, out_cap, out_len) == AEAD_OK
                       ? 2 : -1;
        }
        if (!client && st->hdr.slot >= 5 && !st->hdr.server_fin_sent) {
            if (out_cap < hs_finished_bytes(st)) {
                return -1;
            }
            return hs_build_finished(st, 0, out, out_cap, out_len) == AEAD_OK
                       ? 2 : -1;
        }
        return 0;
    }
    if (client) {
        if (st->hdr.slot >= 7 && !st->hdr.ccs_sent) {
            if (out_cap < 1u) {
                return -1;
            }
            out[0] = 0x01u;
            *out_len = 1u;
            st->hdr.ccs_sent = 1u;
            return 1;
        }
        if (st->hdr.slot >= 7 && st->hdr.ccs_sent
            && !st->hdr.client_fin_sent) {
            if (out_cap < hs_finished_bytes(st)) {
                return -1;
            }
            return hs_build_finished(st, 1, out, out_cap, out_len) == AEAD_OK
                       ? 2 : -1;
        }
    } else {
        /* RFC 5246 s.7.3: the server sends its ChangeCipherSpec only after
         * the client's ChangeCipherSpec + Finished (slot >= 9), never right
         * after ServerHelloDone. */
        if (st->hdr.slot >= 9 && !st->hdr.ccs_sent) {
            if (out_cap < 1u) {
                return -1;
            }
            out[0] = 0x01u;
            *out_len = 1u;
            st->hdr.ccs_sent = 1u;
            return 1;
        }
        if (st->hdr.slot >= 9 && st->hdr.ccs_sent
            && !st->hdr.server_fin_sent) {
            if (out_cap < hs_finished_bytes(st)) {
                return -1;
            }
            return hs_build_finished(st, 0, out, out_cap, out_len) == AEAD_OK
                       ? 2 : -1;
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

/* Reject key inputs that would not fit: silent truncation would derive keys
 * from a different secret than the caller supplied. */
static aead_status hs_validate_keys(const aead_tls_hs_keys *keys)
{
    if (keys == NULL) {
        return AEAD_OK;
    }
    if (keys->ecdhe_shared != NULL
        && keys->ecdhe_shared_len > AEAD_TLS_HS_SECRET_MAX) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (keys->premaster_secret != NULL
        && keys->premaster_secret_len > TLS_HS_PREMASTER_BYTES) {
        return AEAD_ERR_INVALID_ARG;
    }
    return AEAD_OK;
}

/* Copy the raw key inputs and (re)derive the TLS 1.3 early secret. */
static aead_status hs_set_key_inputs(tls_hs_state *st,
                                     const aead_tls_hs_keys *keys)
{
    aead_status rc;

    if (keys->client_random != NULL) {
        memcpy(st->hdr.client_random, keys->client_random, 32u);
    }
    if (keys->server_random != NULL) {
        memcpy(st->hdr.server_random, keys->server_random, 32u);
    }
    if (keys->ecdhe_shared != NULL && keys->ecdhe_shared_len != 0u) {
        memcpy(st->hdr.shared, keys->ecdhe_shared, keys->ecdhe_shared_len);
    }
    if (keys->premaster_secret != NULL && keys->premaster_secret_len != 0u) {
        memcpy(st->hdr.premaster, keys->premaster_secret,
               keys->premaster_secret_len);
        st->hdr.premaster_len = (uint8_t)keys->premaster_secret_len;
    }
    if (st->hdr.version == AEAD_TLS_VERSION_TLS1_3) {
        rc = aead_tls13_early_secret((aead_digest_alg)st->hdr.alg, keys->psk,
                                     keys->psk_len, st->hdr.early);
        if (rc != AEAD_OK) {
            return rc;
        }
        st->hdr.milestones |= AEAD_TLS_HS_MILESTONE_EARLY;
    }
    return AEAD_OK;
}

aead_status aead_tls_handshake_init(aead_tls_handshake *hs,
                                     aead_tls_hs_role role, uint16_t version,
                                     aead_digest_alg alg,
                                     const aead_tls_suite_info *suite,
                                     const aead_tls_hs_keys *keys)
{
    tls_hs_state *st;
    aead_status rc;
    size_t hash_len;

    (void)suite;
    if (hs == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    rc = hs_validate_keys(keys);
    if (rc != AEAD_OK) {
        aead_secure_zero(hs, sizeof(*hs));
        return rc;
    }
    if (role != AEAD_TLS_HS_CLIENT && role != AEAD_TLS_HS_SERVER) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (version != AEAD_TLS_VERSION_TLS1_2
        && version != AEAD_TLS_VERSION_TLS1_3) {
        return AEAD_ERR_INVALID_ARG;
    }
    hash_len = aead_digest_out_bytes(alg);
    if (hash_len == 0u || hash_len > AEAD_TLS_HS_SECRET_MAX) {
        return AEAD_ERR_INVALID_ARG;
    }

    memset(hs, 0, sizeof(*hs));
    st = hs_state(hs);
    rc = aead_digest_init(&st->transcript, alg);
    if (rc != AEAD_OK) {
        aead_secure_zero(hs, sizeof(*hs));
        return rc;
    }
    st->hdr.magic = TLS_HS_MAGIC;
    st->hdr.version = version;
    st->hdr.role = (uint8_t)role;
    st->hdr.alg = (uint8_t)alg;
    st->hdr.secret_len = (uint8_t)hash_len;
    st->hdr.slot = 0u;

    if (keys != NULL) {
        rc = hs_set_key_inputs(st, keys);
        if (rc != AEAD_OK) {
            aead_secure_zero(hs, sizeof(*hs));
            return rc;
        }
    }
    return AEAD_OK;
}

aead_status aead_tls_handshake_set_keys(aead_tls_handshake *hs,
                                        const aead_tls_hs_keys *keys)
{
    tls_hs_state *st;
    aead_status rc;

    if (hs == NULL || keys == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    st = hs_state(hs);
    if (st->hdr.magic != TLS_HS_MAGIC) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (st->hdr.failed != 0u) {
        return AEAD_ERR_STATE;
    }
    rc = hs_validate_keys(keys);
    if (rc != AEAD_OK) {
        return rc;
    }
    return hs_set_key_inputs(st, keys);
}

aead_tls_hs_event aead_tls_handshake_step(aead_tls_handshake *hs,
                                          const uint8_t *in, size_t in_len,
                                          uint8_t *out, size_t out_cap,
                                          size_t *out_len)
{
    tls_hs_state *st;
    aead_status rc;
    size_t off;

    if (out_len != NULL) {
        *out_len = 0u;
    }
    if (hs == NULL) {
        return AEAD_TLS_HS_ERROR;
    }
    st = hs_state(hs);
    if (st->hdr.magic != TLS_HS_MAGIC) {
        return AEAD_TLS_HS_ERROR;
    }
    if (st->hdr.failed != 0u || st->hdr.closed != 0u) {
        return AEAD_TLS_HS_ERROR;
    }

    if (in != NULL && in_len != 0u) {
        off = 0u;
        while (off + 4u <= in_len) {
            size_t blen = ((size_t)in[off + 1u] << 16)
                          | ((size_t)in[off + 2u] << 8)
                          | (size_t)in[off + 3u];

            if (off + 4u + blen > in_len) {
                return AEAD_TLS_HS_ERROR;
            }
            rc = hs_feed(st, in + off, 4u + blen);
            if (rc != AEAD_OK) {
                return AEAD_TLS_HS_ERROR;
            }
            off += 4u + blen;
        }
        if (off != in_len) {
            return AEAD_TLS_HS_ERROR;
        }
    }

    if (out != NULL) {
        size_t n = 0u;
        int kind = hs_next_out(st, out, out_cap, &n);

        if (kind == -1) {
            /* A message is due but the caller supplied too small a buffer:
             * report it instead of silently returning WANT_READ forever. */
            return AEAD_TLS_HS_ERROR;
        }
        if (kind != 0) {
            if (out_len != NULL) {
                *out_len = n;
            }
            if (kind == 2) {
                if (st->hdr.role == AEAD_TLS_HS_CLIENT) {
                    st->hdr.client_fin_sent = 1u;
                } else {
                    st->hdr.server_fin_sent = 1u;
                }
            }
            return AEAD_TLS_HS_WANT_WRITE;
        }
    }

    if ((st->hdr.milestones & AEAD_TLS_HS_MILESTONE_COMPLETE) != 0u) {
        return AEAD_TLS_HS_DONE;
    }
    return AEAD_TLS_HS_WANT_READ;
}

aead_status aead_tls_handshake_change_cipher_spec(aead_tls_handshake *hs)
{
    tls_hs_state *st;

    if (hs == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    st = hs_state(hs);
    if (st->hdr.magic != TLS_HS_MAGIC) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (st->hdr.failed != 0u) {
        return AEAD_ERR_STATE;
    }
    if (st->hdr.version == AEAD_TLS_VERSION_TLS1_2) {
        if (st->hdr.slot < 5u) {
            return AEAD_ERR_STATE;
        }
    } else {
        if (st->hdr.slot != 1u) {
            return AEAD_ERR_STATE;
        }
    }
    /* Record the peer's ChangeCipherSpec.  This is deliberately distinct from
     * the FSM's own outbound CCS (ccs_sent): recording a CCS received from
     * the peer must never suppress the ChangeCipherSpec the FSM still owes. */
    st->hdr.ccs_recv = 1u;
    return AEAD_OK;
}

aead_status aead_tls_handshake_alert(aead_tls_handshake *hs, uint8_t level,
                                     uint8_t description)
{
    tls_hs_state *st;

    (void)description;
    if (hs == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    st = hs_state(hs);
    if (st->hdr.magic != TLS_HS_MAGIC) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (level == 2u) {
        st->hdr.failed = 1u;
        st->hdr.closed = 1u;
    } else if (level == 1u) {
        if ((st->hdr.milestones & AEAD_TLS_HS_MILESTONE_COMPLETE) == 0u) {
            st->hdr.closed = 1u;
        }
    }
    return AEAD_OK;
}

aead_status aead_tls_handshake_transcript_hash(aead_tls_handshake *hs,
                                               uint8_t *out, size_t out_cap,
                                               size_t *out_len)
{
    if (hs == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (hs_state_c(hs)->hdr.magic != TLS_HS_MAGIC) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    return hs_transcript(hs_state_c(hs), out, out_cap, out_len);
}

aead_status aead_tls_handshake_finished(aead_tls_handshake *hs, int is_client,
                                        uint8_t *out, size_t out_len)
{
    tls_hs_state *st;
    size_t produced = 0u;

    if (hs == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    st = hs_state(hs);
    if (st->hdr.magic != TLS_HS_MAGIC) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    return hs_build_finished(st, is_client, out, out_len, &produced);
}

aead_status aead_tls_handshake_verify_finished(aead_tls_handshake *hs,
                                                int is_client,
                                                const uint8_t *verify_data,
                                                size_t verify_len)
{
    const tls_hs_state *st;
    uint8_t expect[AEAD_TLS_HS_SECRET_MAX + 4u];
    size_t want_len = 0u;
    aead_status rc;

    if (hs == NULL || verify_data == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    st = hs_state_c(hs);
    if (st->hdr.magic != TLS_HS_MAGIC) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    /* verify_data has a fixed protocol length: HashLen for TLS 1.3
     * (RFC 8446 s.4.4.3) and exactly 12 bytes for TLS 1.2
     * (RFC 5246 s.7.4.9).  A shorter buffer must never be accepted just
     * because its leading bytes happen to match. */
    want_len = (st->hdr.version == AEAD_TLS_VERSION_TLS1_3)
                   ? aead_digest_out_bytes((aead_digest_alg)st->hdr.alg)
                   : (size_t)AEAD_TLS12_VERIFY_DATA_BYTES;
    if (want_len == 0u || verify_len != want_len) {
        return AEAD_ERR_INVALID_ARG;
    }
    rc = aead_tls_handshake_finished(hs, is_client, expect, sizeof(expect));
    if (rc != AEAD_OK) {
        return rc;
    }
    /* The message header is not part of the verify_data comparison. */
    return (aead_ct_memcmp(expect + 4u, verify_data, verify_len) == 0)
               ? AEAD_OK
               : AEAD_ERR_AUTH_FAILED;
}

aead_status aead_tls_handshake_secret(const aead_tls_handshake *hs,
                                      unsigned milestone, uint8_t *out,
                                      size_t out_cap, size_t *out_len)
{
    const tls_hs_state *st;
    const uint8_t *src;
    size_t len;

    if (hs == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    st = hs_state_c(hs);
    if (st->hdr.magic != TLS_HS_MAGIC) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    /* After a fatal alert (or a closed handshake) the derived secrets must no
     * longer be handed out. */
    if (st->hdr.failed != 0u || st->hdr.closed != 0u) {
        return AEAD_ERR_STATE;
    }
    if (milestone == AEAD_TLS_HS_MILESTONE_EARLY) {
        src = st->hdr.early;
        len = st->hdr.secret_len;
    } else if (milestone == AEAD_TLS_HS_MILESTONE_HANDSHAKE) {
        if (st->hdr.version == AEAD_TLS_VERSION_TLS1_3) {
            src = st->hdr.handshake;
            len = st->hdr.secret_len;
        } else {
            src = st->hdr.master_secret;
            len = AEAD_TLS12_MASTER_SECRET_BYTES;
        }
    } else if (milestone == AEAD_TLS_HS_MILESTONE_C_HS) {
        src = st->hdr.c_hs;
        len = st->hdr.secret_len;
    } else if (milestone == AEAD_TLS_HS_MILESTONE_S_HS) {
        src = st->hdr.s_hs;
        len = st->hdr.secret_len;
    } else if (milestone == AEAD_TLS_HS_MILESTONE_C_AP) {
        src = st->hdr.c_ap;
        len = st->hdr.secret_len;
    } else if (milestone == AEAD_TLS_HS_MILESTONE_S_AP) {
        src = st->hdr.s_ap;
        len = st->hdr.secret_len;
    } else if (milestone == AEAD_TLS_HS_MILESTONE_APPLICATION) {
        /* The application traffic secret is direction-dependent: a server
         * reads with s_ap, a client with c_ap (RFC 8446 s.7.1). */
        if (st->hdr.version == AEAD_TLS_VERSION_TLS1_3) {
            src = (st->hdr.role == AEAD_TLS_HS_SERVER) ? st->hdr.s_ap
                                                       : st->hdr.c_ap;
            len = st->hdr.secret_len;
        } else {
            return AEAD_ERR_STATE;
        }
    } else if (milestone == AEAD_TLS_HS_MILESTONE_COMPLETE) {
        if (st->hdr.version == AEAD_TLS_VERSION_TLS1_3) {
            src = st->hdr.master;
            len = st->hdr.secret_len;
        } else {
            return AEAD_ERR_STATE;
        }
    } else {
        return AEAD_ERR_INVALID_ARG;
    }
    if ((st->hdr.milestones & milestone) == 0u) {
        return AEAD_ERR_STATE;
    }
    if (out_cap < len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    memcpy(out, src, len);
    if (out_len != NULL) {
        *out_len = len;
    }
    return AEAD_OK;
}

aead_tls_hs_state aead_tls_handshake_state(const aead_tls_handshake *hs)
{
    const tls_hs_state *st;

    if (hs == NULL) {
        return AEAD_TLS_HS_STATE_FAILED;
    }
    st = hs_state_c(hs);
    if (st->hdr.magic != TLS_HS_MAGIC) {
        return AEAD_TLS_HS_STATE_FAILED;
    }
    if (st->hdr.failed != 0u) {
        return AEAD_TLS_HS_STATE_FAILED;
    }
    if (st->hdr.closed != 0u) {
        return AEAD_TLS_HS_STATE_CLOSED;
    }
    if ((st->hdr.milestones & AEAD_TLS_HS_MILESTONE_COMPLETE) != 0u) {
        return AEAD_TLS_HS_STATE_CONNECTED;
    }
    if (st->hdr.slot == 0u) {
        return AEAD_TLS_HS_STATE_INIT;
    }
    if (st->hdr.slot == 1u) {
        return AEAD_TLS_HS_STATE_CLIENT_HELLO;
    }
    switch (slot_phase(st)) {
    case 0u:
        return AEAD_TLS_HS_STATE_SERVER_HELLO;
    case 1u:
        return AEAD_TLS_HS_STATE_SERVER_FLIGHT;
    case 2u:
        return AEAD_TLS_HS_STATE_CLIENT_FLIGHT;
    default:
        return AEAD_TLS_HS_STATE_HANDSHAKE_DONE;
    }
}

aead_tls_hs_role aead_tls_handshake_role(const aead_tls_handshake *hs)
{
    if (hs == NULL) {
        return AEAD_TLS_HS_CLIENT;
    }
    return (aead_tls_hs_role)hs_state_c(hs)->hdr.role;
}

uint16_t aead_tls_handshake_version(const aead_tls_handshake *hs)
{
    if (hs == NULL) {
        return 0u;
    }
    return hs_state_c(hs)->hdr.version;
}

unsigned aead_tls_handshake_milestones(const aead_tls_handshake *hs)
{
    if (hs == NULL) {
        return 0u;
    }
    return hs_state_c(hs)->hdr.milestones;
}

void aead_tls_handshake_clear(aead_tls_handshake *hs)
{
    if (hs == NULL) {
        return;
    }
    aead_secure_zero(hs, sizeof(*hs));
}
