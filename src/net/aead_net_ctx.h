/*
 * aead_net_ctx.h -- L3.3 transport context: epoll+EPOLLET on Linux, an IOCP
 * completion port on Windows.
 *
 * This is the optional non-Asio transport the spec allows: a consumer that
 * does not want Boost.Asio can drive aead::tls::stream with this context
 * instead.  The context owns the reactor; sockets register their interest and
 * the context dispatches completions.
 *
 * The Linux path uses level-triggered-safe edge-triggered epoll (EPOLLET):
 * a readiness notification means "call read/write until EAGAIN", never "read
 * once and assume the buffer is drained".  The Windows path uses overlapped
 * I/O and a completion port.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_NET_CTX_H
#define AEAD_NET_CTX_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct aead_net_ctx aead_net_ctx;

/* Create the reactor.  Returns 0 on success, -1 on failure. */
int aead_net_ctx_create(aead_net_ctx **out);

/* Destroy the reactor and release its OS resources. */
void aead_net_ctx_destroy(aead_net_ctx *ctx);

/*
 * Block until at least one completion is ready (or the timeout expires) and
 * dispatch it.  `timeout_ms` < 0 waits forever; 0 polls.
 * Returns the number of completions dispatched (>= 0) or -1 on error.
 */
int aead_net_run(aead_net_ctx *ctx, int timeout_ms);

/*
 * Internal: called by the reactor when a socket operation completes.
 * `bytes` is the number of bytes transferred (0 on failure/timeout) and
 * `err` is 0 on success or the socket error code.  The reactor uses this on
 * both platforms: on Linux it is the edge-triggered readiness dispatch, on
 * Windows it is the IOCP completion dispatch carrying the transferred count.
 * Returns 0 on success, -1 on failure.
 */
struct aead_net_socket;
int aead_net_socket_on_ready(struct aead_net_socket *s, int readable,
                             int writable, size_t bytes, int err);

/* Internal: the epoll fd (Linux) or the IOCP handle (Windows), used by the
 * socket layer to (re)arm interest.  Returns -1 on non-Linux. */
long aead_net_ctx_native_fd(const aead_net_ctx *ctx);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_NET_CTX_H */
