


























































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










































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































































    AEAD_CHECK(aead_tls_handshake_secret(&hs, AEAD_TLS_HS_MILESTONE_EARLY, sec,
                                         sizeof(sec), &sec_len) == AEAD_OK);
    expect_hex("RFC 8448 s.4 early secret (set_keys)", sec, sec_len,
               "9b2188e9b2fc6d64d71dc329900e20bb41915000f678aa839cbb797cb7d8332c");

    /* The same length limits as init() apply. */
    {
        static const uint8_t big[AEAD_TLS_HS_ECDHE_MAX + 1u] = { 0u };

        memset(&keys, 0, sizeof(keys));
        keys.ecdhe_shared = big;
        keys.ecdhe_shared_len = sizeof(big);
        AEAD_CHECK(aead_tls_handshake_set_keys(&hs, &keys)
                   == AEAD_ERR_INVALID_ARG);
    }
    aead_tls_handshake_clear(&hs);
}

/* ------------------------------------------------------------------ */
/* TLS 1.0 / 1.1: MD5+SHA-1 PRF key schedule and MD5||SHA-1 Finished    */
/* (RFC 2246 s.5, s.6.3, s.8.1, s.7.4.9).  The vectors are OpenSSL-      */
/* derived (tests/api/tls_legacy_vectors.h).                            */
/* ------------------------------------------------------------------ */

/* Drive the full client flight up to and including the client Finished. */
static void tls10_client_flight(aead_tls_handshake *hs, uint8_t *out,
                                size_t out_cap, size_t *out_len,
                                uint8_t *sec, size_t sec_cap, size_t *sec_len)
{
    static const uint8_t body[8] = { 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u };
    uint8_t msg[64];
    size_t msg_len = 0;

    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_CLIENT_HELLO, body, sizeof(body));
    AEAD_CHECK(step(hs, msg, msg_len, out, out_cap, out_len) == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_SERVER_HELLO, body, sizeof(body));
    AEAD_CHECK(step(hs, msg, msg_len, out, out_cap, out_len) == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_CERTIFICATE, body, sizeof(body));
    AEAD_CHECK(step(hs, msg, msg_len, out, out_cap, out_len) == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_SERVER_KEY_EXCHANGE, body, sizeof(body));
    AEAD_CHECK(step(hs, msg, msg_len, out, out_cap, out_len) == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_SERVER_HELLO_DONE, body, sizeof(body));
    AEAD_CHECK(step(hs, msg, msg_len, out, out_cap, out_len) == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_CLIENT_KEY_EXCHANGE, body, sizeof(body));
    AEAD_CHECK(step(hs, msg, msg_len, out, out_cap, out_len) == AEAD_TLS_HS_WANT_WRITE);
    AEAD_CHECK_EQ_U64(*out_len, 1u);
    AEAD_CHECK_EQ_U64(out[0], 0x01u);   /* ChangeCipherSpec */

    AEAD_CHECK(aead_tls_handshake_secret(hs, AEAD_TLS_HS_MILESTONE_HANDSHAKE,
                                         sec, sec_cap, sec_len) == AEAD_OK);
    AEAD_CHECK_EQ_U64(*sec_len, 48u);
    AEAD_CHECK_EQ_MEM(sec, tls10_master, 48u);

    /* The transcript is MD5(handshake_messages) || SHA1(handshake_messages). */
    AEAD_CHECK(aead_tls_handshake_transcript_hash(hs, sec, sec_cap, sec_len)
               == AEAD_OK);
    AEAD_CHECK_EQ_U64(*sec_len, 36u);
    AEAD_CHECK_EQ_MEM(sec, tls10_md5_hs, 16u);
    AEAD_CHECK_EQ_MEM(sec + 16u, tls10_sha1_hs, 20u);

    AEAD_CHECK(step(hs, NULL, 0u, out, out_cap, out_len) == AEAD_TLS_HS_WANT_WRITE);
    AEAD_CHECK_EQ_U64(*out_len, 4u + 12u);
    AEAD_CHECK_EQ_U64(out[0], AEAD_TLS_HS_MSG_FINISHED);
    AEAD_CHECK_EQ_MEM(out + 4u, tls10_fin_c, 12u);
    AEAD_CHECK(aead_tls_handshake_verify_finished(hs, 1, out + 4u, 12u)
               == AEAD_OK);
    /* Feed the client Finished back so the transcript includes it: the
     * server's Finished is computed over it (RFC 5246 s.7.4.9). */
    AEAD_CHECK(step(hs, out, *out_len, out, out_cap, out_len)
               == AEAD_TLS_HS_WANT_READ);
}

AEAD_TEST(tls_hs_tls10_client)
{
    aead_tls_handshake hs;
    aead_tls_hs_keys keys;
    uint8_t out[128];
    uint8_t sec[128];
    uint8_t msg[64];
    size_t out_len = 0;
    size_t sec_len = 0;
    size_t msg_len = 0;
    static const uint16_t versions[2] = { AEAD_TLS_VERSION_TLS1_1,
                                         AEAD_TLS_VERSION_TLS1_0 };
    size_t vi;
    uint16_t v;

    /* TLS 1.1 and TLS 1.0 share the MD5+SHA-1 PRF, so both must reproduce
     * the same OpenSSL-derived master_secret / key_block / Finished. */
    for (vi = 0u; vi < sizeof(versions) / sizeof(versions[0]); vi++) {
        v = versions[vi];
        memset(&keys, 0, sizeof(keys));
        keys.premaster_secret = tls10_premaster;
        keys.premaster_secret_len = sizeof(tls10_premaster);
        keys.client_random = tls10_cr;
        keys.server_random = tls10_sr;

        AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_CLIENT, v,
                                           AEAD_DIGEST_SHA256, NULL, &keys)
                   == AEAD_OK);
        AEAD_CHECK(aead_tls_handshake_version(&hs) == v);
        tls10_client_flight(&hs, out, sizeof(out), &out_len, sec, sizeof(sec),
                            &sec_len);

        /* The client key block is the TLS 1.0/1.1 key expansion. */
        AEAD_CHECK(aead_tls10_key_block(tls10_master, tls10_cr, tls10_sr, sec,
                                        sizeof(tls10_keyblock))
                   == AEAD_OK);
        AEAD_CHECK_EQ_MEM(sec, tls10_keyblock, sizeof(tls10_keyblock));

        /* The server Finished completes the handshake; it is computed over
         * the transcript that already includes the client Finished.  The
         * server's ChangeCipherSpec precedes it (RFC 2246 s.7.4.9). */
        AEAD_CHECK(aead_tls_handshake_change_cipher_spec(&hs) == AEAD_OK);
        msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_FINISHED,
                        tls10_fin_s_full, sizeof(tls10_fin_s_full));
        AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
                   == AEAD_TLS_HS_DONE);
        aead_tls_handshake_clear(&hs);
    }
}

AEAD_TEST(tls_hs_tls10_server)
{
    aead_tls_handshake hs;
    aead_tls_hs_keys keys;
    static const uint8_t body[8] = { 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u };
    uint8_t out[128];
    uint8_t sec[128];
    uint8_t msg[64];
    size_t out_len = 0;
    size_t sec_len = 0;
    size_t msg_len = 0;

    memset(&keys, 0, sizeof(keys));
    keys.premaster_secret = tls10_premaster;
    keys.premaster_secret_len = sizeof(tls10_premaster);
    keys.client_random = tls10_cr;
    keys.server_random = tls10_sr;

    AEAD_CHECK(aead_tls_handshake_init(&hs, AEAD_TLS_HS_SERVER,
                                       AEAD_TLS_VERSION_TLS1_0,
                                       AEAD_DIGEST_SHA256, NULL, &keys)
               == AEAD_OK);

    /* The server's own flight uses the same synthetic bodies as the client
     * test, so the client Finished is the OpenSSL-derived tls10_fin_c. */
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_CLIENT_HELLO, body, sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_SERVER_HELLO, body, sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_CERTIFICATE, body, sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_SERVER_KEY_EXCHANGE, body, sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_SERVER_HELLO_DONE, body, sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);

    /* The server must wait for the client flight before its own CCS. */
    AEAD_CHECK(step(&hs, NULL, 0u, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);

    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_CLIENT_KEY_EXCHANGE, body, sizeof(body));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_READ);

    AEAD_CHECK(aead_tls_handshake_secret(&hs, AEAD_TLS_HS_MILESTONE_HANDSHAKE,
                                         sec, sizeof(sec), &sec_len)
               == AEAD_OK);
    AEAD_CHECK_EQ_U64(sec_len, 48u);
    AEAD_CHECK_EQ_MEM(sec, tls10_master, 48u);

    /* The client Finished unlocks the server's CCS + Finished.  Its
     * ChangeCipherSpec precedes it (RFC 5246 s.7.4.9), so record it. */
    AEAD_CHECK(aead_tls_handshake_change_cipher_spec(&hs) == AEAD_OK);
    msg_len = mkmsg(msg, sizeof(msg), AEAD_TLS_HS_MSG_FINISHED, tls10_fin_c,
                    sizeof(tls10_fin_c));
    AEAD_CHECK(step(&hs, msg, msg_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_WRITE);
    AEAD_CHECK_EQ_U64(out_len, 1u);
    AEAD_CHECK_EQ_U64(out[0], 0x01u);
    AEAD_CHECK(step(&hs, NULL, 0u, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_WANT_WRITE);
    AEAD_CHECK_EQ_U64(out_len, 4u + 12u);
    AEAD_CHECK_EQ_U64(out[0], AEAD_TLS_HS_MSG_FINISHED);
    /* The server's own Finished is self-consistent (its transcript includes
     * the client Finished, so it is not tls10_fin_s). */
    AEAD_CHECK(aead_tls_handshake_verify_finished(&hs, 0, out + 4u, 12u)
               == AEAD_OK);
    AEAD_CHECK(step(&hs, out, out_len, out, sizeof(out), &out_len)
               == AEAD_TLS_HS_DONE);
    aead_tls_handshake_clear(&hs);
