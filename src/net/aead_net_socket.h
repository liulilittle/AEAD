/*
 * aead_net_socket.h -- L3.3 non-blocking TCP socket with completion callbacks.
 *
 * The contract is the one Asio's AsyncReadStream / AsyncWriteStream expose:
 * aead_net_read()/aead_net_write() start an operation, the callback is invoked
 * exactly once with (0, n) on success or (errno, 0) on failure, and
 * aead_net_run() drives the reactor.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_NET_SOCKET_H
#define AEAD_NET_SOCKET_H

#include "aead_net_ctx.h"

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*aead_net_cb)(void *user, int err, size_t n);

typedef struct aead_net_socket aead_net_socket;

/* Create a non-blocking TCP socket bound to `ctx`. */
int aead_net_socket_create(aead_net_ctx *ctx, aead_net_socket **out);

/* Close and free the socket. */
void aead_net_socket_destroy(aead_net_socket *s);

/* Initiate a non-blocking connect.  The callback fires when it completes
 * (success or failure); on EINPROGRESS the socket registers EPOLLOUT. */
int aead_net_tcp_connect(aead_net_socket *s, const char *ip,
                         unsigned short port, aead_net_cb cb, void *user);

/* Bind + listen. */
int aead_net_tcp_listen(aead_net_socket *s, const char *ip,
                        unsigned short port, int backlog);

/* Accept one connection into a new socket.  Returns 0 on success. */
int aead_net_tcp_accept(aead_net_socket *listen, aead_net_socket **out);

/* Start an asynchronous read.  The callback fires once. */
int aead_net_read(aead_net_socket *s, void *buf, size_t len,
                  aead_net_cb cb, void *user);

/* Start an asynchronous write.  The callback fires once. */
int aead_net_write(aead_net_socket *s, const void *buf, size_t len,
                   aead_net_cb cb, void *user);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_NET_SOCKET_H */
