/*
 * aead_net_socket.c -- L3.3 non-blocking TCP socket.
 *
 * Linux: epoll with EPOLLET.  A readiness notification is a promise that the
 * fd will stay readable/writable until the operation returns EAGAIN, so the
 * read/write helpers drain in a loop.  A single EPOLLIN|EPOLLOUT|EPOLLET
 * registration is armed for the socket's whole life and the pending-operation
 * flags decide what to do on each wakeup.
 *
 * Windows: overlapped WSARecv/WSASend with an IOCP completion port.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_net_socket.h"
#include "aead_net_socket_internal.h"

#include <stdlib.h>
#include <string.h>

#ifdef _WIN32

static int set_nonblocking(SOCKET fd)
{
    u_long mode = 1;
    return ioctlsocket(fd, (int)FIONBIO, &mode);
}

/* Bounded copy that always NUL-terminates (avoids the strncpy C4996 warning
 * and the partial-fill behaviour of strncpy). */
static void copy_ip(char *dst, const char *src, size_t cap)
{
    size_t i = 0;

    while (i + 1u < cap && src[i] != '\0') {
        dst[i] = src[i];
        ++i;
    }
    dst[i] = '\0';
}

/* ConnectEx is a Winsock extension function; its address must be fetched from
 * the socket that will use it.  The pointer is process-global once resolved. */
static LPFN_CONNECTEX g_connectex = NULL;

static int ensure_connectex(SOCKET fd)
{
    GUID guid = WSAID_CONNECTEX;
    DWORD bytes = 0;

    if (g_connectex != NULL) {
        return 0;
    }
    if (WSAIoctl(fd, SIO_GET_EXTENSION_FUNCTION_POINTER, &guid, sizeof(guid),
                 &g_connectex, sizeof(g_connectex), &bytes, NULL, NULL) != 0) {
        return -1;
    }
    return 0;
}

/* Associate the socket with the context's completion port.  The completion
 * key is the socket pointer, so GetQueuedCompletionStatus can recover it.
 * FILE_SKIP_COMPLETION_PORT_ON_SUCCESS keeps an operation that completes
 * synchronously (the call returns 0) from also posting a packet, so the inline
 * fast path is the only notification and a reused OVERLAPPED can never be hit
 * by a stale completion packet. */
static int iocp_associate(aead_net_socket *s)
{
    HANDLE h = CreateIoCompletionPort((HANDLE)s->fd, s->ctx->iocp,
                                      (ULONG_PTR)s, 0);
    if (h == NULL) {
        return -1;
    }
    (void)SetFileCompletionNotificationModes(
        (HANDLE)s->fd, FILE_SKIP_COMPLETION_PORT_ON_SUCCESS);
    return 0;
}

static void finish_read(aead_net_socket *s, int err, size_t n)
{
    aead_net_cb cb = s->rcb;
    void *u = s->ruser;

    s->rcb = NULL;
    s->ruser = NULL;
    s->ractive = 0;
    if (cb != NULL) {
        cb(u, err, n);
    }
}

static void read_issue(aead_net_socket *s);

/* A read completed (inline or via the port).  Keep issuing until the whole
 * requested length is filled, mirroring the Linux EPOLLET drain: a partial
 * transfer is a successful completion, not a reason to wait for the next
 * completion packet. */
static void read_complete(aead_net_socket *s, int err, size_t n)
{
    if (s == NULL || !s->ractive) {
        return;
    }
    if (err == 0 && n > 0u) {
        s->rdone += n;
        if (s->rdone < s->rlen) {
            read_issue(s);
            return;
        }
        finish_read(s, 0, s->rdone);
        return;
    }
    if (err == 0) {
        finish_read(s, 0, s->rdone);
        return;
    }
    finish_read(s, err, 0);
}

static void read_issue(aead_net_socket *s)
{
    WSABUF wb;
    DWORD flags = 0;
    DWORD n = 0;
    int rc;

    if (!s->ractive) {
        return;
    }
    memset(&s->rov, 0, sizeof(s->rov));
    wb.buf = (CHAR *)s->rbuf + s->rdone;
    wb.len = (ULONG)(s->rlen - s->rdone);
    rc = WSARecv(s->fd, &wb, 1, &n, &flags, &s->rov, NULL);
    if (rc == 0) {
        read_complete(s, 0, (size_t)n);
        return;
    }
    if (WSAGetLastError() != WSA_IO_PENDING) {
        finish_read(s, WSAGetLastError(), 0);
    }
}

static void finish_write(aead_net_socket *s, int err, size_t n)
{
    aead_net_cb cb = s->wcb;
    void *u = s->wuser;

    s->wcb = NULL;
    s->wuser = NULL;
    s->wactive = 0;
    if (cb != NULL) {
        cb(u, err, n);
    }
}

static void write_issue(aead_net_socket *s);

static void write_complete(aead_net_socket *s, int err, size_t n)
{
    if (s == NULL || !s->wactive) {
        return;
    }
    if (err == 0 && n > 0u) {
        s->wdone += n;
        if (s->wdone < s->wlen) {
            write_issue(s);
            return;
        }
        finish_write(s, 0, s->wdone);
        return;
    }
    finish_write(s, err, 0);
}

static void write_issue(aead_net_socket *s)
{
    WSABUF wb;
    DWORD n = 0;
    int rc;

    if (!s->wactive) {
        return;
    }
    memset(&s->wov, 0, sizeof(s->wov));
    wb.buf = (CHAR *)s->wbuf + s->wdone;
    wb.len = (ULONG)(s->wlen - s->wdone);
    rc = WSASend(s->fd, &wb, 1, &n, 0, &s->wov, NULL);
    if (rc == 0) {
        write_complete(s, 0, (size_t)n);
        return;
    }
    if (WSAGetLastError() != WSA_IO_PENDING) {
        finish_write(s, WSAGetLastError(), 0);
    }
}

static void finish_connect(aead_net_socket *s, int err)
{
    aead_net_cb cb = s->ccb;
    void *u = s->cuser;

    s->ccb = NULL;
    s->cuser = NULL;
    s->cactive = 0;
    if (err == 0) {
        /* Make the connected context usable (getpeername/shutdown/...). */
        (void)setsockopt(s->fd, SOL_SOCKET, SO_UPDATE_CONNECT_CONTEXT, NULL,
                         0);
    }
    if (cb != NULL) {
        cb(u, err, 0u);
    }
}

/*
 * IOCP completion dispatch.  `bytes`/`err` come from the reactor, which read
 * them with WSAGetOverlappedResult, so a partial transfer is reported with its
 * true count and a failed completion is reported as an error.  The direction
 * is chosen by the reactor from the OVERLAPPED pointer, never from hEvent
 * (Winsock validates hEvent on WSASend/WSARecv, so a bogus tag is rejected). */
int aead_net_socket_on_ready(struct aead_net_socket *s, int readable,
                             int writable, size_t bytes, int err)
{
    if (s == NULL) {
        return -1;
    }
    if (readable) {
        read_complete(s, err, bytes);
    }
    if (writable) {
        write_complete(s, err, bytes);
    }
    return 0;
}

/* Connect completion: ConnectEx finished (inline or via the completion port). */
int aead_net_socket_on_connect(struct aead_net_socket *s, int err)
{
    if (s == NULL) {
        return -1;
    }
    finish_connect(s, err);
    return 0;
}

int aead_net_socket_create(aead_net_ctx *ctx, aead_net_socket **out)
{
    aead_net_socket *s;

    if (out == NULL || ctx == NULL) {
        return -1;
    }
    s = (aead_net_socket *)calloc(1, sizeof(*s));
    if (s == NULL) {
        return -1;
    }
    s->fd = INVALID_SOCKET;
    s->ctx = ctx;
    *out = s;
    return 0;
}

void aead_net_socket_destroy(aead_net_socket *s)
{
    if (s == NULL) {
        return;
    }
    if (s->fd != INVALID_SOCKET) {
        closesocket(s->fd);
        s->fd = INVALID_SOCKET;
    }
    free(s);
}

int aead_net_tcp_connect(aead_net_socket *s, const char *ip,
                         unsigned short port, aead_net_cb cb, void *user)
{
    struct sockaddr_in sa;
    struct sockaddr_in local;
    DWORD sent = 0;
    BOOL ok;

    if (s == NULL || ip == NULL || s->cactive) {
        return -1;
    }
    if (s->fd == INVALID_SOCKET) {
        s->fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (s->fd == INVALID_SOCKET) {
            return -1;
        }
        set_nonblocking(s->fd);
        if (iocp_associate(s) != 0) {
            closesocket(s->fd);
            s->fd = INVALID_SOCKET;
            return -1;
        }
    }
    if (ensure_connectex(s->fd) != 0) {
        return -1;
    }
    /* ConnectEx requires the socket to be bound before it is called. */
    memset(&local, 0, sizeof(local));
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_ANY);
    local.sin_port = 0;
    if (bind(s->fd, (struct sockaddr *)&local, sizeof(local)) != 0) {
        return -1;
    }
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons(port);
    if (inet_pton(AF_INET, ip, &sa.sin_addr) != 1) {
        return -1;
    }
    copy_ip(s->ip, ip, sizeof(s->ip));
    s->port = port;
    s->ccb = cb;
    s->cuser = user;
    s->cactive = 1;
    memset(&s->cov, 0, sizeof(s->cov));
    ok = g_connectex(s->fd, (struct sockaddr *)&sa, sizeof(sa), NULL, 0, &sent,
                     &s->cov);
    if (ok) {
        /* Immediate success: the connection is established inline. */
        finish_connect(s, 0);
        return 0;
    }
    {
        int werr = WSAGetLastError();
        if (werr != WSA_IO_PENDING) {
            finish_connect(s, werr);
        }
    }
    return 0;
}

int aead_net_tcp_listen(aead_net_socket *s, const char *ip,
                        unsigned short port, int backlog)
{
    struct sockaddr_in sa;
    int one = 1;

    if (s == NULL || s->fd != INVALID_SOCKET) {
        return -1;
    }
    s->fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s->fd == INVALID_SOCKET) {
        return -1;
    }
    setsockopt(s->fd, SOL_SOCKET, SO_REUSEADDR, (const char *)&one,
               sizeof(one));
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons(port);
    if (inet_pton(AF_INET, ip, &sa.sin_addr) != 1) {
        sa.sin_addr.s_addr = INADDR_ANY;
    }
    if (bind(s->fd, (struct sockaddr *)&sa, sizeof(sa)) != 0) {
        return -1;
    }
    if (listen(s->fd, backlog) != 0) {
        return -1;
    }
    set_nonblocking(s->fd);
    if (iocp_associate(s) != 0) {
        closesocket(s->fd);
        s->fd = INVALID_SOCKET;
        return -1;
    }
    return 0;
}

int aead_net_tcp_accept(aead_net_socket *listen, aead_net_socket **out)
{
    SOCKET fd;
    aead_net_socket *s;

    if (listen == NULL || out == NULL || listen->fd == INVALID_SOCKET) {
        return -1;
    }
    fd = accept(listen->fd, NULL, NULL);
    if (fd == INVALID_SOCKET) {
        return -1;
    }
    s = (aead_net_socket *)calloc(1, sizeof(*s));
    if (s == NULL) {
        closesocket(fd);
        return -1;
    }
    s->fd = fd;
    s->ctx = listen->ctx;
    set_nonblocking(fd);
    if (iocp_associate(s) != 0) {
        closesocket(fd);
        free(s);
        return -1;
    }
    *out = s;
    return 0;
}

int aead_net_read(aead_net_socket *s, void *buf, size_t len,
                  aead_net_cb cb, void *user)
{
    if (s == NULL || s->ractive) {
        return -1;
    }
    s->rbuf = buf;
    s->rlen = len;
    s->rdone = 0u;
    s->rcb = cb;
    s->ruser = user;
    s->ractive = 1;
    read_issue(s);
    return 0;
}

int aead_net_write(aead_net_socket *s, const void *buf, size_t len,
                   aead_net_cb cb, void *user)
{
    if (s == NULL || s->wactive) {
        return -1;
    }
    s->wbuf = buf;
    s->wlen = len;
    s->wdone = 0u;
    s->wcb = cb;
    s->wuser = user;
    s->wactive = 1;
    write_issue(s);
    return 0;
}

#else /* Linux epoll + EPOLLET */

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>

static int set_nonblocking(int fd)
{
    int fl = fcntl(fd, F_GETFL, 0);
    if (fl < 0) {
        return -1;
    }
    return fcntl(fd, F_SETFL, fl | O_NONBLOCK);
}

static void ep_arm(aead_net_socket *s)
{
    struct epoll_event ev;
    int epfd = (int)aead_net_ctx_native_fd(s->ctx);

    ev.events = (uint32_t)(EPOLLIN | EPOLLOUT | EPOLLET);
    ev.data.ptr = s;
    if (epfd >= 0) {
        epoll_ctl(epfd, EPOLL_CTL_ADD, s->fd, &ev);
    }
}

static void finish_read(aead_net_socket *s, int err, size_t n)
{
    aead_net_cb cb = s->rcb;
    void *u = s->ruser;

    s->rcb = NULL;
    s->ruser = NULL;
    s->ractive = 0;
    if (cb != NULL) {
        cb(u, err, n);
    }
}

/*
 * Edge-triggered drain: keep recv()ing until the socket would block.  A
 * partial read followed by EAGAIN is a successful completion, not a reason to
 * wait for another event (the data is already in our buffer).
 */
static void read_try(aead_net_socket *s)
{
    for (;;) {
        ssize_t n = recv(s->fd, (char *)s->rbuf + s->rdone,
                         s->rlen - s->rdone, 0);
        if (n > 0) {
            s->rdone += (size_t)n;
            if (s->rdone == s->rlen) {
                finish_read(s, 0, s->rdone);
                return;
            }
            continue;
        }
        if (n == 0) {
            finish_read(s, 0, s->rdone);
            return;
        }
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            if (s->rdone > 0) {
                finish_read(s, 0, s->rdone);
            }
            return;
        }
        finish_read(s, errno, 0);
        return;
    }
}

static void finish_write(aead_net_socket *s, int err, size_t n)
{
    aead_net_cb cb = s->wcb;
    void *u = s->wuser;

    s->wcb = NULL;
    s->wuser = NULL;
    s->wactive = 0;
    if (cb != NULL) {
        cb(u, err, n);
    }
}

static void write_try(aead_net_socket *s)
{
    while (s->wdone < s->wlen) {
        ssize_t n = send(s->fd, (const char *)s->wbuf + s->wdone,
                         s->wlen - s->wdone, MSG_NOSIGNAL);
        if (n > 0) {
            s->wdone += (size_t)n;
            continue;
        }
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            return;
        }
        if (n < 0 && errno == EINTR) {
            continue;
        }
        finish_write(s, n < 0 ? errno : 0, s->wdone);
        return;
    }
    finish_write(s, 0, s->wdone);
}

static void finish_connect(aead_net_socket *s, int err)
{
    aead_net_cb cb = s->ccb;
    void *u = s->cuser;

    s->ccb = NULL;
    s->cuser = NULL;
    s->cactive = 0;
    if (cb != NULL) {
        cb(u, err, 0u);
    }
}

static void connect_try(aead_net_socket *s)
{
    struct sockaddr_in sa;
    int r;
    int err = 0;
    socklen_t elen = sizeof(err);

    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons(s->port);
    inet_pton(AF_INET, s->ip, &sa.sin_addr);
    r = connect(s->fd, (struct sockaddr *)&sa, sizeof(sa));
    if (r == 0) {
        finish_connect(s, 0);
        return;
    }
    if (errno == EINPROGRESS) {
        return;
    }
    if (getsockopt(s->fd, SOL_SOCKET, SO_ERROR, &err, &elen) == 0 && err != 0) {
        finish_connect(s, err);
        return;
    }
    finish_connect(s, errno);
}

int aead_net_socket_on_ready(struct aead_net_socket *s, int readable,
                             int writable, size_t bytes, int err)
{
    (void)bytes;
    (void)err;
    if (s == NULL) {
        return -1;
    }
    if (readable && s->ractive) {
        read_try(s);
    }
    if (writable && s->wactive) {
        write_try(s);
    }
    if (writable && s->cactive) {
        connect_try(s);
    }
    return 0;
}

int aead_net_socket_create(aead_net_ctx *ctx, aead_net_socket **out)
{
    aead_net_socket *s;

    if (out == NULL || ctx == NULL) {
        return -1;
    }
    s = (aead_net_socket *)calloc(1, sizeof(*s));
    if (s == NULL) {
        return -1;
    }
    s->fd = -1;
    s->ctx = ctx;
    *out = s;
    return 0;
}

void aead_net_socket_destroy(aead_net_socket *s)
{
    if (s == NULL) {
        return;
    }
    if (s->fd >= 0) {
        close(s->fd);
        s->fd = -1;
    }
    free(s);
}

int aead_net_tcp_connect(aead_net_socket *s, const char *ip,
                         unsigned short port, aead_net_cb cb, void *user)
{
    struct sockaddr_in sa;

    if (s == NULL || ip == NULL || s->cactive) {
        return -1;
    }
    if (s->fd < 0) {
        s->fd = socket(AF_INET, SOCK_STREAM, 0);
        if (s->fd < 0) {
            return -1;
        }
        set_nonblocking(s->fd);
        ep_arm(s);
    }
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons(port);
    if (inet_pton(AF_INET, ip, &sa.sin_addr) != 1) {
        return -1;
    }
    strncpy(s->ip, ip, sizeof(s->ip) - 1u);
    s->port = port;
    s->ccb = cb;
    s->cuser = user;
    s->cactive = 1;
    connect_try(s);
    return 0;
}

int aead_net_tcp_listen(aead_net_socket *s, const char *ip,
                        unsigned short port, int backlog)
{
    struct sockaddr_in sa;
    int one = 1;

    if (s == NULL || s->fd >= 0) {
        return -1;
    }
    s->fd = socket(AF_INET, SOCK_STREAM, 0);
    if (s->fd < 0) {
        return -1;
    }
    setsockopt(s->fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons(port);
    if (inet_pton(AF_INET, ip, &sa.sin_addr) != 1) {
        sa.sin_addr.s_addr = INADDR_ANY;
    }
    if (bind(s->fd, (struct sockaddr *)&sa, sizeof(sa)) != 0) {
        return -1;
    }
    if (listen(s->fd, backlog) != 0) {
        return -1;
    }
    set_nonblocking(s->fd);
    ep_arm(s);
    return 0;
}

int aead_net_tcp_accept(aead_net_socket *listen, aead_net_socket **out)
{
    int fd;
    aead_net_socket *s;

    if (listen == NULL || out == NULL || listen->fd < 0) {
        return -1;
    }
    fd = accept(listen->fd, NULL, NULL);
    if (fd < 0) {
        return -1;
    }
    s = (aead_net_socket *)calloc(1, sizeof(*s));
    if (s == NULL) {
        close(fd);
        return -1;
    }
    s->fd = fd;
    s->ctx = listen->ctx;
    set_nonblocking(fd);
    ep_arm(s);
    *out = s;
    return 0;
}

int aead_net_read(aead_net_socket *s, void *buf, size_t len,
                  aead_net_cb cb, void *user)
{
    if (s == NULL || s->ractive) {
        return -1;
    }
    s->rbuf = buf;
    s->rlen = len;
    s->rdone = 0u;
    s->rcb = cb;
    s->ruser = user;
    s->ractive = 1;
    read_try(s);
    return 0;
}

int aead_net_write(aead_net_socket *s, const void *buf, size_t len,
                   aead_net_cb cb, void *user)
{
    if (s == NULL || s->wactive) {
        return -1;
    }
    s->wbuf = buf;
    s->wlen = len;
    s->wdone = 0u;
    s->wcb = cb;
    s->wuser = user;
    s->wactive = 1;
    write_try(s);
    return 0;
}

#endif
