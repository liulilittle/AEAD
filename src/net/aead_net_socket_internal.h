/*
 * aead_net_socket_internal.h -- private socket layout shared by the reactor
 * (aead_net_ctx.c) and the socket layer (aead_net_socket.c).
 *
 * Not part of the public API.  The reactor needs the SOCKET handle to query
 * overlapped results; the socket layer needs the full state.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_NET_SOCKET_INTERNAL_H
#define AEAD_NET_SOCKET_INTERNAL_H

#include "aead_net_ctx_internal.h"
#include "aead_net_socket.h"

#include <stddef.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <mswsock.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

#ifdef _WIN32
/* Internal: called by the IOCP reactor when a ConnectEx operation completes.
 * `err` is 0 on success or the Winsock error code. */
int aead_net_socket_on_connect(struct aead_net_socket *s, int err);
#endif

#ifdef __cplusplus
}
#endif

struct aead_net_socket {
#ifdef _WIN32
    SOCKET fd;
#else
    int fd;
#endif
    aead_net_ctx *ctx;
    /* read */
    void *rbuf;
    size_t rlen, rdone;
    aead_net_cb rcb;
    void *ruser;
    int ractive;
#ifdef _WIN32
    WSAOVERLAPPED rov;
#endif
    /* write */
    const void *wbuf;
    size_t wlen, wdone;
    aead_net_cb wcb;
    void *wuser;
    int wactive;
#ifdef _WIN32
    WSAOVERLAPPED wov;
#endif
    /* connect */
    aead_net_cb ccb;
    void *cuser;
    int cactive;
#ifdef _WIN32
    WSAOVERLAPPED cov;
#endif
    char ip[64];
    unsigned short port;
};

#ifdef __cplusplus
}
#endif

#endif /* AEAD_NET_SOCKET_INTERNAL_H */
