






































































































































































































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

int main(int argc, char **argv)
{
    static const char label1[] = "tctp-data-v1";
    static const char label2[] = "exp label";
    static const unsigned char context[] = { 0x01u, 0x02u, 0x03u, 0x04u };
    unsigned char out[32];

    if (argc != 3) {
        fprintf(stderr, "usage: %s <cert.pem> <key.pem>\n", argv[0]);
        return 2;
    }

    /* TLS 1.2, no context (use_context = 0). */
    if (run_handshake(argv[1], argv[2], 0, out, sizeof(out), (const unsigned char *)label1,
                      strlen(label1), NULL, 0u, 0) != 0) {
        fprintf(stderr, "tls1.2 handshake failed\n");
        return 1;
    }
    printf("tls12_empty\n");
    print_hex("cr", g_cr, sizeof(g_cr));
    print_hex("sr", g_sr, sizeof(g_sr));
    print_hex("secret", g_secret, g_secret_len);
    print_hex("export", out, sizeof(out));

    /* TLS 1.2, non-empty context. */
    if (run_handshake(argv[1], argv[2], 0, out, sizeof(out), (const unsigned char *)label2,
                      strlen(label2), context, sizeof(context), 1) != 0) {
        fprintf(stderr, "tls1.2 context handshake failed\n");
        return 1;
    }
    printf("tls12_context\n");
    print_hex("cr", g_cr, sizeof(g_cr));
    print_hex("sr", g_sr, sizeof(g_sr));
    print_hex("secret", g_secret, g_secret_len);
    print_hex("export", out, sizeof(out));

    /* TLS 1.3, no context. */
    if (run_handshake(argv[1], argv[2], 1, out, sizeof(out), (const unsigned char *)label1,
                      strlen(label1), NULL, 0u, 0) != 0) {
        fprintf(stderr, "tls1.3 handshake failed\n");
        return 1;
    }
    printf("tls13_empty\n");
    print_hex("cr", g_cr, sizeof(g_cr));
    print_hex("sr", g_sr, sizeof(g_sr));
    print_hex("secret", g_secret, g_secret_len);
    print_hex("export", out, sizeof(out));

    /* TLS 1.3, non-empty context. */
    if (run_handshake(argv[1], argv[2], 1, out, sizeof(out), (const unsigned char *)label2,
                      strlen(label2), context, sizeof(context), 1) != 0) {
        fprintf(stderr, "tls1.3 context handshake failed\n");
        return 1;
    }
    printf("tls13_context\n");
    print_hex("cr", g_cr, sizeof(g_cr));
    print_hex("sr", g_sr, sizeof(g_sr));
    print_hex("secret", g_secret, g_secret_len);
    print_hex("export", out, sizeof(out));

    return 0;
}
