/*
 * aead_net_ctx_internal.h -- private reactor layout shared by aead_net_ctx.c
 * and aead_net_socket.c.
 *
 * Not part of the public API.  The socket layer needs the IOCP handle (or the
 * epoll fd on Linux) to associate a socket with the reactor.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_NET_CTX_INTERNAL_H
#define AEAD_NET_CTX_INTERNAL_H

#include "aead_net_ctx.h"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

struct aead_net_ctx {
#ifdef _WIN32
    HANDLE iocp;
#else
    int epfd;
#endif
};

#ifdef __cplusplus
}
#endif

#endif /* AEAD_NET_CTX_INTERNAL_H */
