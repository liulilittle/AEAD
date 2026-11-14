





























































































































































































































































        ERR_print_errors_fp(stderr);
        pthread_join(th, &ret);
        close(fds[0]);
        close(fds[1]);
        goto done;
    }
    /* The server thread reads the application data; write from the client so
     * the record is produced while both ends are still open. */
    if (SSL_write(client, appdata, (int)appdata_len) != (int)appdata_len) {
        fprintf(stderr, "ORACLE: SSL_write failed\n");
        ERR_print_errors_fp(stderr);
        pthread_join(th, &ret);
        close(fds[0]);
        close(fds[1]);
        goto done;
    }
    pthread_join(th, &ret);
    close(fds[0]);
    close(fds[1]);

    if (SSL_get_client_random(client, g_cr, sizeof(g_cr)) != sizeof(g_cr)
        || SSL_get_server_random(client, g_sr, sizeof(g_sr)) != sizeof(g_sr)) {
        fprintf(stderr, "ORACLE: random capture failed\n");
        goto done;
    }
    /* Both exporter flavours come from the SAME handshake: a second handshake
     * would use fresh randoms and a fresh master_secret, so the context
     * vector would not correspond to the captured cr/sr/master. */
    if (SSL_export_keying_material(client, exporter, exporter_len,
                                   (const char *)label, label_len, NULL, 0u,
                                   0) != 1
        || SSL_export_keying_material(client, exporter_ctx, exporter_ctx_len,
                                      (const char *)label, label_len, context,
                                      context_len, 1) != 1) {
        fprintf(stderr, "ORACLE: exporter failed\n");
        goto done;
    }
    /* The server thread already read the application data. */
    n = g_srv_rd_len;
    if (n != (int)appdata_len || memcmp(g_srv_rd, appdata, appdata_len) != 0) {
        fprintf(stderr, "ORACLE: server read n=%d appdata_len=%zu\n", n,
                appdata_len);
        goto done;
    }
    g_rec_pt_len = appdata_len;
    memcpy(g_rec_pt, appdata, appdata_len);
    rc = 0;

done:
    if (client != NULL) {
        SSL_free(client);
    }
    if (server != NULL) {
        SSL_free(server);
    }
    if (cctx != NULL) {
        SSL_CTX_free(cctx);
    }
    if (sctx != NULL) {
        SSL_CTX_free(sctx);
    }
    if (rc != 0) {
        fprintf(stderr, "ORACLE: fail rc=%d\n", rc);
        ERR_print_errors_fp(stderr);
    }
    return rc;
}

static void print_hex(const char *tag, const unsigned char *p, size_t n)
{
    size_t i;

    printf("%s=", tag);
    for (i = 0u; i < n; i++) {
        printf("%02x", p[i]);
    }
    printf("\n");
}

static int run_case(const char *cert, const char *key, const char *name,
                    unsigned version, const char *cipher_list)
{
    static const char label1[] = "tctp-legacy-v1";
    static const unsigned char context[] = { 0x01u, 0x02u, 0x03u, 0x04u };
    static const unsigned char appdata[13] = {
        'l','e','g','a','c','y',' ','a','p','p','d','a','t'
    };
    unsigned char exp1[32];
    unsigned char exp2[32];

    if (run_handshake(cert, key, version, 0u, cipher_list, exp1, sizeof(exp1),
                      exp2, sizeof(exp2), (const unsigned char *)label1,
                      strlen(label1), context, sizeof(context), appdata,
                      sizeof(appdata)) != 0) {
        fprintf(stderr, "%s handshake failed\n", name);
        return 1;
    }
    printf("%s_empty\n", name);
    printf("version=0x%04x\n", version);
    print_hex("cr", g_cr, sizeof(g_cr));
    print_hex("sr", g_sr, sizeof(g_sr));
    print_hex("secret", g_secret, g_secret_len);
    print_hex("export", exp1, sizeof(exp1));
    print_hex("export_ctx", exp2, sizeof(exp2));
    printf("have_rec=%d\n", g_have_rec);
    printf("rec_version=0x%04x\n", g_rec_version);
    print_hex("rec_body", g_rec_body, g_rec_len);
    print_hex("rec_pt", g_rec_pt, g_rec_pt_len);

    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: %s <cert.pem> <key.pem>\n", argv[0]);
        return 2;
    }

    if (run_case(argv[1], argv[2], "tls10", TLS1_VERSION, "AES128-SHA")
        || run_case(argv[1], argv[2], "tls11", TLS1_1_VERSION, "AES128-SHA")
        || run_case(argv[1], argv[2], "tls12cbc", TLS1_2_VERSION,
                    "ECDHE-RSA-AES128-SHA")
        || run_case(argv[1], argv[2], "tls12aead", TLS1_2_VERSION,
                    "ECDHE-RSA-AES128-GCM-SHA256")) {
        return 1;
    }
    return 0;
}
