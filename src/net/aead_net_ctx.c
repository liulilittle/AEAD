/*
 * aead_net_ctx.c -- reactor: epoll+EPOLLET (Linux) / IOCP (Windows).
 *
 * See aead_net_ctx.h.  The Linux path registers interest with EPOLLET so a
 * readiness notification always means "drain until EAGAIN"; the socket layer
 * is responsible for the drain loop.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_net_ctx.h"
#include "aead_net_ctx_internal.h"
#include "aead_net_socket_internal.h"

#include <stdlib.h>

#ifdef _WIN32

#include <winsock2.h>
#include <ws2tcpip.h>
#include <mswsock.h>

/* Winsock must be started once per process before any socket call.  A
 * reference count keeps WSACleanup balanced with aead_net_ctx_create. */
static LONG g_wsa_refs = 0;

static int ensure_wsa_started(void)
{
    WSADATA wsa;
    int rc;

    if (InterlockedIncrement(&g_wsa_refs) > 1) {
        return 0;
    }
    rc = WSAStartup(MAKEWORD(2, 2), &wsa);
    if (rc != 0) {
        InterlockedDecrement(&g_wsa_refs);
        return -1;
    }
    return 0;
}

int aead_net_ctx_create(aead_net_ctx **out)
{
    aead_net_ctx *ctx;

    if (out == NULL) {
        return -1;
    }
    if (ensure_wsa_started() != 0) {
        return -1;
    }
    ctx = (aead_net_ctx *)calloc(1, sizeof(*ctx));
    if (ctx == NULL) {
        return -1;
    }
    ctx->iocp = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 0);
    if (ctx->iocp == NULL) {
        free(ctx);
        return -1;
    }
    *out = ctx;
    return 0;
}

void aead_net_ctx_destroy(aead_net_ctx *ctx)
{
    if (ctx == NULL) {
        return;
    }
    CloseHandle(ctx->iocp);
    free(ctx);
    if (InterlockedDecrement(&g_wsa_refs) == 0) {
        WSACleanup();
    }
}

long aead_net_ctx_native_fd(const aead_net_ctx *ctx)
{
    if (ctx == NULL) {
        return -1;
    }
    /* On Windows the reactor handle is the IOCP handle, not an fd. */
    return (long)(intptr_t)ctx->iocp;
}

/*
 * IOCP dispatch.  The completion key is the aead_net_socket pointer; the
 * OVERLAPPED pointer itself carries the direction (&s->wov = write,
 * &s->rov = read, otherwise ConnectEx).  The transferred byte count comes from
 * WSAGetOverlappedResult so a partial read/write is reported correctly and a
 * failed completion is reported as an error, never as success.
 */
int aead_net_run(aead_net_ctx *ctx, int timeout_ms)
{
    DWORD n = 0;
    ULONG_PTR key = 0;
    OVERLAPPED *ov = NULL;
    struct aead_net_socket *s;
    DWORD flags = 0;
    int readable;
    int writable;
    int err;

    if (ctx == NULL) {
        return -1;
    }
    (void)GetQueuedCompletionStatus(ctx->iocp, &n, &key, &ov,
                                    timeout_ms < 0 ? INFINITE
                                                   : (DWORD)timeout_ms);
    if (ov == NULL) {
        /* Timeout, or a failure with no completion packet. */
        return 0;
    }
    s = (struct aead_net_socket *)key;
    if (s == NULL) {
        return 0;
    }
    /* n is valid only when ok is TRUE; re-query for the authoritative count
     * and error so a failed completion is never treated as a success. */
    if (!WSAGetOverlappedResult(s->fd, (LPWSAOVERLAPPED)ov, &n, FALSE,
                                &flags)) {
        n = 0;
        err = WSAGetLastError();
    } else {
        err = 0;
    }
    writable = 0;
    readable = 0;
    /* The direction is the OVERLAPPED pointer itself: &s->wov is a write,
     * &s->rov is a read, anything else is a ConnectEx completion.  hEvent is
     * never used as a tag because Winsock validates it on WSASend/WSARecv. */
    if (ov == (OVERLAPPED *)&s->wov) {
        writable = 1;
    } else if (ov == (OVERLAPPED *)&s->rov) {
        readable = 1;
    } else {
        aead_net_socket_on_connect(s, err);
        return 1;
    }
    aead_net_socket_on_ready(s, readable, writable, (size_t)n, err);
    return 1;
}

#else /* Linux epoll + EPOLLET */

#include <sys/epoll.h>
#include <unistd.h>

int aead_net_ctx_create(aead_net_ctx **out)
{
    aead_net_ctx *ctx;

    if (out == NULL) {
        return -1;
    }
    ctx = (aead_net_ctx *)calloc(1, sizeof(*ctx));
    if (ctx == NULL) {
        return -1;
    }
    ctx->epfd = epoll_create1(EPOLL_CLOEXEC);
    if (ctx->epfd < 0) {
        free(ctx);
        return -1;
    }
    *out = ctx;
    return 0;
}

void aead_net_ctx_destroy(aead_net_ctx *ctx)
{
    if (ctx == NULL) {
        return;
    }
    close(ctx->epfd);
    free(ctx);
}

long aead_net_ctx_native_fd(const aead_net_ctx *ctx)
{
    if (ctx == NULL) {
        return -1;
    }
    return (long)ctx->epfd;
}

int aead_net_run(aead_net_ctx *ctx, int timeout_ms)
{
    struct epoll_event evs[64];
    int n;
    int i;

    if (ctx == NULL) {
        return -1;
    }
    n = epoll_wait(ctx->epfd, evs, 64, timeout_ms);
    if (n < 0) {
        return -1;
    }
    for (i = 0; i < n; ++i) {
        struct aead_net_socket *s =
            (struct aead_net_socket *)evs[i].data.ptr;
        int readable =
            (evs[i].events & (EPOLLIN | EPOLLHUP | EPOLLERR)) != 0;
        int writable = (evs[i].events & EPOLLOUT) != 0;

        if (s != NULL) {
            aead_net_socket_on_ready(s, readable, writable, 0u, 0);
        }
    }
    return n;
}

#endif
