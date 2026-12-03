/*
 * tls_oracle.c -- OpenSSL 3.0.13 differential oracle for the SP5 TLS work.
 *
 * Runs a REAL in-process TLS 1.2 and TLS 1.3 handshake (client thread vs
 * server thread over a socketpair), captures the handshake secrets through
 * the keylog callback, and prints the exporter output of
 * SSL_export_keying_material for a frozen label/context.
 *
 * The generated vectors are baked into tests/api/sp5_tls_vectors.h and
 * tests/api/sp5_tls_oracle.h (consumed by tests/api/test_tls_sp5.c) so the
 * ctest binary is deterministic and does not need the certificate files at
 * run time.  This program is a generator, not a test: it exits 0 and prints
 * one line per case.
 *
 * Usage: tls_oracle <cert.pem> <key.pem>
 *
 * Link: libssl + libcrypto + pthread.  Only built when CMake finds OpenSSL and
 * is not cross-compiling (see tests/api/CMakeLists.txt).
 */
#include <openssl/ssl.h>
#include <openssl/err.h>

#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static unsigned char g_cr[32];
static unsigned char g_sr[32];
static unsigned char g_secret[64];
static size_t g_secret_len;

static int hex2bin(const char *hex, unsigned char *out, size_t out_len)
{
    size_t n = strlen(hex);
    size_t i;

    if (n / 2u > out_len) {
        return -1;
    }
    for (i = 0u; i < n / 2u; i++) {
        unsigned v;

        if (sscanf(hex + 2u * i, "%2x", &v) != 1) {
            return -1;
        }
        out[i] = (unsigned char)v;
    }
    return 0;
}

static void keylog_cb(const SSL *ssl, const char *line)
{
    const char *sp1;
    const char *sp2;
    size_t labellen;

    (void)ssl;
    sp1 = strchr(line, ' ');
    if (sp1 == NULL) {
        return;
    }
    sp2 = strchr(sp1 + 1, ' ');
    if (sp2 == NULL) {
        return;
    }
    labellen = (size_t)(sp1 - line);
    if (labellen == strlen("CLIENT_RANDOM")
        && memcmp(line, "CLIENT_RANDOM", labellen) == 0) {
        (void)hex2bin(sp1 + 1, g_cr, sizeof(g_cr));
        (void)hex2bin(sp2 + 1, g_secret, sizeof(g_secret));
        g_secret_len = strlen(sp2 + 1) / 2u;
    } else if (labellen == strlen("EXPORTER_SECRET")
               && memcmp(line, "EXPORTER_SECRET", labellen) == 0) {
        (void)hex2bin(sp1 + 1, g_cr, sizeof(g_cr));
        (void)hex2bin(sp2 + 1, g_secret, sizeof(g_secret));
        g_secret_len = strlen(sp2 + 1) / 2u;
    }
}

typedef struct server_arg {
    SSL *ssl;
    int fd;
} server_arg;

static void *server_thread(void *p)
{
    server_arg *a = (server_arg *)p;

    if (SSL_set_fd(a->ssl, a->fd) != 1
        || SSL_accept(a->ssl) != 1) {
        return (void *)1;
    }
    return (void *)0;
}

/* Returns 0 on success; fills g_cr/g_sr/g_secret. */
static int run_handshake(const char *cert, const char *key, int tls13,
                         unsigned char *exporter, size_t exporter_len,
                         const unsigned char *label, size_t label_len,
                         const unsigned char *context, size_t context_len,
                         int use_context)
{
    SSL_CTX *sctx;
    SSL_CTX *cctx;
    SSL *server = NULL;
    SSL *client = NULL;
    int fds[2];
    pthread_t th;
    server_arg sa;
    void *ret;
    int rc = -1;

    sctx = SSL_CTX_new(TLS_server_method());
    cctx = SSL_CTX_new(TLS_client_method());
    if (sctx == NULL || cctx == NULL) {
        goto done;
    }
    if (tls13) {
        SSL_CTX_set_min_proto_version(sctx, TLS1_3_VERSION);
        SSL_CTX_set_max_proto_version(sctx, TLS1_3_VERSION);
        SSL_CTX_set_min_proto_version(cctx, TLS1_3_VERSION);
        SSL_CTX_set_max_proto_version(cctx, TLS1_3_VERSION);
    } else {
        SSL_CTX_set_min_proto_version(sctx, TLS1_2_VERSION);
        SSL_CTX_set_max_proto_version(sctx, TLS1_2_VERSION);
        SSL_CTX_set_min_proto_version(cctx, TLS1_2_VERSION);
        SSL_CTX_set_max_proto_version(cctx, TLS1_2_VERSION);
    }
    SSL_CTX_set_keylog_callback(sctx, keylog_cb);
    /* Pin SHA-256 suites so the vectors use a known PRF hash; otherwise the
     * TLS 1.3 default (TLS_AES_256_GCM_SHA384) yields 48-byte secrets. */
    if (tls13) {
        SSL_CTX_set_ciphersuites(sctx, "TLS_AES_128_GCM_SHA256");
        SSL_CTX_set_ciphersuites(cctx, "TLS_AES_128_GCM_SHA256");
    } else {
        SSL_CTX_set_cipher_list(sctx, "ECDHE-RSA-AES128-GCM-SHA256");
        SSL_CTX_set_cipher_list(cctx, "ECDHE-RSA-AES128-GCM-SHA256");
    }
    if (SSL_CTX_use_certificate_file(sctx, cert, SSL_FILETYPE_PEM) != 1
        || SSL_CTX_use_PrivateKey_file(sctx, key, SSL_FILETYPE_PEM) != 1
        || SSL_CTX_check_private_key(sctx) != 1) {
        goto done;
    }
    SSL_CTX_set_verify(cctx, SSL_VERIFY_NONE, NULL);

    server = SSL_new(sctx);
    client = SSL_new(cctx);
    if (server == NULL || client == NULL) {
        goto done;
    }
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, fds) != 0) {
        goto done;
    }
    SSL_set_connect_state(client);
    SSL_set_accept_state(server);
    SSL_set_fd(client, fds[1]);

    sa.ssl = server;
    sa.fd = fds[0];
    if (pthread_create(&th, NULL, server_thread, &sa) != 0) {
        close(fds[0]);
        close(fds[1]);
        goto done;
    }
    if (SSL_connect(client) != 1) {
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
        goto done;
    }
    if (SSL_export_keying_material(client, exporter, exporter_len,
                                   (const char *)label, label_len, context,
                                   context_len, use_context) != 1) {
        goto done;
    }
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
