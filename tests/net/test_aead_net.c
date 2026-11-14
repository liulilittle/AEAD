/*
 * test_aead_net.c -- L3.3 raw socket layer: epoll+EPOLLET read/write drain and
 * IOCP completion (the latter is compiled on Windows and exercised there).
 *
 * The test is a loopback echo: it connects, accepts, sends a payload, echoes it
 * back through the ET drain loop and checks the bytes are identical.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_net_ctx.h"
#include "aead_net_socket.h"

#include <stdio.h>
#include <string.h>

#define TEST_PORT 45679

static int g_connected = 0;
static int g_accepted = 0;
static int g_read_done = 0;
static int g_write_done = 0;
static int g_read_err = 0;
static int g_write_err = 0;
static size_t g_read_n = 0;
static size_t g_write_n = 0;
static char g_payload[128];
static char g_echo[128];

static void on_connect(void *user, int err, size_t n)
{
    (void)user;
    (void)n;
    if (err == 0) {
        g_connected = 1;
    }
}

static void on_read(void *user, int err, size_t n)
{
    (void)user;
    g_read_err = err;
    g_read_n = n;
    g_read_done = 1;
}

static void on_write(void *user, int err, size_t n)
{
    (void)user;
    g_write_err = err;
    g_write_n = n;
    g_write_done = 1;
}

static void run_until(volatile int *flag, aead_net_ctx *ctx)
{
    int guard = 0;
    while (*flag == 0 && guard++ < 2000000) {
        aead_net_run(ctx, 1);
    }
}

int main(void)
{
    aead_net_ctx *ctx = NULL;
    aead_net_socket *listener = NULL;
    aead_net_socket *client = NULL;
    aead_net_socket *server = NULL;
    size_t i;

    if (aead_net_ctx_create(&ctx) != 0) {
        printf("FAIL ctx_create\n");
        return 1;
    }
    if (aead_net_socket_create(ctx, &listener) != 0
        || aead_net_tcp_listen(listener, "127.0.0.1", TEST_PORT, 8) != 0) {
        printf("FAIL listen\n");
        return 1;
    }
    if (aead_net_socket_create(ctx, &client) != 0
        || aead_net_tcp_connect(client, "127.0.0.1", TEST_PORT, on_connect,
                                NULL) != 0) {
        printf("FAIL connect\n");
        return 1;
    }
    run_until(&g_connected, ctx);
    if (!g_connected) {
        printf("FAIL connect did not complete\n");
        return 1;
    }
    if (aead_net_tcp_accept(listener, &server) != 0) {
        printf("FAIL accept\n");
        return 1;
    }
    g_accepted = 1;

    for (i = 0; i < sizeof(g_payload); ++i) {
        g_payload[i] = (char)(i * 7u + 1u);
    }

    /* Client -> server. */
    if (aead_net_write(client, g_payload, sizeof(g_payload), on_write, NULL)
        != 0) {
        printf("FAIL write\n");
        return 1;
    }
    run_until(&g_write_done, ctx);
    if (g_write_err != 0 || g_write_n != sizeof(g_payload)) {
        printf("FAIL write result err=%d n=%zu\n", g_write_err,
                    g_write_n);
        return 1;
    }
    if (aead_net_read(server, g_echo, sizeof(g_echo), on_read, NULL) != 0) {
        printf("FAIL read\n");
        return 1;
    }
    run_until(&g_read_done, ctx);
    if (g_read_err != 0 || g_read_n != sizeof(g_payload)
        || memcmp(g_echo, g_payload, sizeof(g_payload)) != 0) {
        printf("FAIL read result err=%d n=%zu\n", g_read_err,
                    g_read_n);
        return 1;
    }

    /* Server -> client (the ET write drain path). */
    g_read_done = 0;
    g_read_err = 0;
    g_read_n = 0;
    if (aead_net_write(server, g_payload, sizeof(g_payload), on_write, NULL)
        != 0) {
        printf("FAIL echo write\n");
        return 1;
    }
    run_until(&g_write_done, ctx);
    if (g_write_err != 0 || g_write_n != sizeof(g_payload)) {
        printf("FAIL echo write result\n");
        return 1;
    }
    if (aead_net_read(client, g_echo, sizeof(g_echo), on_read, NULL) != 0) {
        printf("FAIL echo read\n");
        return 1;
    }
    run_until(&g_read_done, ctx);
    if (g_read_err != 0 || g_read_n != sizeof(g_payload)
        || memcmp(g_echo, g_payload, sizeof(g_payload)) != 0) {
        printf("FAIL echo read result\n");
        return 1;
    }

    aead_net_socket_destroy(server);
    aead_net_socket_destroy(client);
    aead_net_socket_destroy(listener);
    aead_net_ctx_destroy(ctx);

    printf("aead_net OK (accepted=%d)\n", g_accepted);
    return 0;
}
