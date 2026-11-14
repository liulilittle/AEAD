/*
 * test_tls_asio.cpp -- SP5b L3 interop tests.
 *
 * These tests exercise aead::tls::stream against the REAL OpenSSL TLS 1.3
 * stack through Boost.Asio's ssl::stream, in both directions:
 *
 *   1. aead::tls::stream client  <-> boost::asio::ssl::stream server
 *   2. boost::asio::ssl::stream client <-> aead::tls::stream server
 *
 * plus negative controls (a corrupted server flight carrying the Finished,
 * and an injected fatal alert), the handler-exactly-once contract, and the
 * "next_layer stays usable after shutdown" contract.
 *
 * The peers run in-process over a loopback TCP connection, so the test is
 * deterministic and does not depend on the openssl CLI.  A separate optional
 * test drives the openssl s_server binary when it is available.
 *
 * Copyright waived (CC0-1.0).
 */
#include <aead/aead_tls_stream.hpp>

#include <boost/asio.hpp>
#include <boost/asio/ssl.hpp>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/x509.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "tls_test_cert.h"

using boost::asio::ip::tcp;
namespace asio = boost::asio;
namespace ssl = boost::asio::ssl;

static int g_fail = 0;
static int g_checks = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!(cond)) {                                                       \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__,     \
                         #cond);                                             \
            ++g_fail;                                                        \
            return 1;                                                        \
        }                                                                    \
    } while (0)

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

static ssl::context make_server_ctx()
{
    ssl::context ctx(ssl::context::tls_server);
    const unsigned char* p = aead_tls_test_cert_der;
    X509* cert = d2i_X509(0, &p, AEAD_TLS_TEST_CERT_DER_LEN);
    if (cert == 0) {
        return ctx;
    }
    SSL_CTX_use_certificate(ctx.native_handle(), cert);
    X509_free(cert);
    const unsigned char* q = aead_tls_test_key_der;
    EVP_PKEY* pk = d2i_PrivateKey(EVP_PKEY_EC, 0, &q,
                                  AEAD_TLS_TEST_KEY_DER_LEN);
    if (pk != 0) {
        SSL_CTX_use_PrivateKey(ctx.native_handle(), pk);
        EVP_PKEY_free(pk);
    }
    return ctx;
}

/* A connected pair of loopback TCP sockets. */
struct conn_pair {
    asio::io_context& io;
    tcp::acceptor acc;
    tcp::socket client;
    tcp::socket server;

    explicit conn_pair(asio::io_context& i)
        : io(i), acc(i, tcp::endpoint(asio::ip::address_v4::loopback(), 0u)),
          client(io), server(io)
    {
        boost::system::error_code ec;
        client.connect(tcp::endpoint(asio::ip::address_v4::loopback(),
                                     acc.local_endpoint().port()), ec);
        if (ec) {
            throw std::runtime_error("connect failed");
        }
        acc.accept(server, ec);
        if (ec) {
            throw std::runtime_error("accept failed");
        }
    }
};

/* ------------------------------------------------------------------ */
/* 1. aead::tls::stream client <-> boost::asio::ssl::stream server     */
/* ------------------------------------------------------------------ */

static int test_client_vs_asio_server()
{
    asio::io_context io;
    conn_pair p(io);
    std::shared_ptr<ssl::context> sctx(new ssl::context(make_server_ctx()));

    aead::tls::stream<tcp::socket> c(std::move(p.client));
    ssl::stream<tcp::socket> s(std::move(p.server), *sctx);

    int ch = -1;
    int sh = -1;
    int ch_calls = 0;
    c.async_handshake(ssl::stream_base::client,
                      [&](boost::system::error_code e) {
                          ++ch_calls;
                          ch = e.value();
                          if (e) {
                              std::fprintf(stderr, "client hs: %s\n",
                                           e.message().c_str());
                          }
                      });
    s.async_handshake(ssl::stream_base::server,
                      [&](boost::system::error_code e) { sh = e.value(); });
    io.run();
    CHECK(ch == 0);
    CHECK(sh == 0);
    CHECK(ch_calls == 1);

    const std::string payload = "aead tls round trip\n";
    std::size_t cn = 0;
    std::size_t sn = 0;
    std::vector<char> sbuf(payload.size() + 16);
    std::vector<char> cbuf(payload.size() + 16);
    c.async_write_some(asio::buffer(payload),
                       [&](boost::system::error_code, std::size_t n) { cn = n; });
    s.async_read_some(asio::buffer(sbuf),
                      [&](boost::system::error_code, std::size_t n) { sn = n; });
    io.restart();
    io.run();
    CHECK(cn == payload.size());
    CHECK(sn == payload.size());
    CHECK(std::memcmp(sbuf.data(), payload.data(), payload.size()) == 0);

    std::size_t swn = 0;
    std::size_t crn = 0;
    s.async_write_some(asio::buffer(sbuf.data(), sn),
                       [&](boost::system::error_code, std::size_t n) { swn = n; });
    c.async_read_some(asio::buffer(cbuf),
                      [&](boost::system::error_code, std::size_t n) { crn = n; });
    io.restart();
    io.run();
    CHECK(swn == sn);
    CHECK(crn == payload.size());
    CHECK(std::memcmp(cbuf.data(), payload.data(), payload.size()) == 0);

    int sd = -1;
    c.async_shutdown([&](boost::system::error_code e) { sd = e.value(); });
    io.restart();
    io.run();
    CHECK(sd == 0);
    CHECK(c.next_layer().is_open());
    return 0;
}

/* ------------------------------------------------------------------ */
/* 2. boost::asio::ssl::stream client <-> aead::tls::stream server     */
/* ------------------------------------------------------------------ */

static int test_asio_client_vs_server()
{
    asio::io_context io;
    conn_pair p(io);
    std::shared_ptr<ssl::context> cctx(new ssl::context(ssl::context::tls_client));
    cctx->set_verify_mode(ssl::verify_none);
#ifdef AEAD_TLS_DEBUG
    SSL_CTX_set_keylog_callback(cctx->native_handle(),
                                [](const SSL*, const char* line) {
                                    std::fprintf(stderr, "KEYLOG %s\n", line);
                                });
#endif

    aead::tls::stream<tcp::socket> s(std::move(p.server));
    s.set_server_certificate(aead_tls_test_cert_der,
                             AEAD_TLS_TEST_CERT_DER_LEN);
    s.set_server_private_key(aead_tls_test_ec_priv,
                             sizeof(aead_tls_test_ec_priv));
    ssl::stream<tcp::socket> c(std::move(p.client), *cctx);

#ifdef AEAD_TLS_DEBUG
    SSL_set_msg_callback(c.native_handle(),
                         [](int write_p, int, int content_type,
                            const void* buf, size_t len, SSL*, void*) {
                             if (content_type == 22 && len >= 1) {
                                 std::fprintf(stderr, "MSG %s type=%d len=%zu\n",
                                              write_p ? "W" : "R",
                                              static_cast<const unsigned char*>(buf)[0],
                                              len);
                             }
                         });
#endif

    int ch = -1;
    int sh = -1;
    c.async_handshake(ssl::stream_base::client,
                      [&](boost::system::error_code e) {
                          ch = e.value();
                          if (e) {
                              std::fprintf(stderr, "client hs: %s\n",
                                           e.message().c_str());
                          }
                      });
    s.async_handshake(ssl::stream_base::server,
                      [&](boost::system::error_code e) {
                          sh = e.value();
                          if (e) {
                              std::fprintf(stderr, "server hs: %s\n",
                                           e.message().c_str());
                          }
                      });
    io.run();
    CHECK(ch == 0);
    CHECK(sh == 0);

    const std::string payload = "reverse direction payload\n";
    std::size_t cn = 0;
    std::size_t sn = 0;
    std::vector<char> cbuf(payload.size() + 16);
    std::vector<char> sbuf(payload.size() + 16);
    c.async_write_some(asio::buffer(payload),
                       [&](boost::system::error_code, std::size_t n) { cn = n; });
    s.async_read_some(asio::buffer(sbuf),
                      [&](boost::system::error_code, std::size_t n) { sn = n; });
    io.restart();
    io.run();
    CHECK(cn == payload.size());
    CHECK(sn == payload.size());
    CHECK(std::memcmp(sbuf.data(), payload.data(), payload.size()) == 0);

    std::size_t swn = 0;
    std::size_t crn = 0;
    s.async_write_some(asio::buffer(sbuf.data(), sn),
                       [&](boost::system::error_code, std::size_t n) { swn = n; });
    c.async_read_some(asio::buffer(cbuf),
                      [&](boost::system::error_code, std::size_t n) { crn = n; });
    io.restart();
    io.run();
    CHECK(swn == sn);
    CHECK(crn == payload.size());
    CHECK(std::memcmp(cbuf.data(), payload.data(), payload.size()) == 0);

    int sd = -1;
    s.async_shutdown([&](boost::system::error_code e) { sd = e.value(); });
    io.restart();
    io.run();
    CHECK(sd == 0);
    CHECK(s.next_layer().is_open());
    return 0;
}

/* ------------------------------------------------------------------ */
/* Negative controls                                                   */
/* ------------------------------------------------------------------ */

/*
 * Forward bytes between two blocking sockets, parsing TLS records so the
 * server->client direction can corrupt the encrypted flight (the record
 * that carries the Finished).  Corrupting the final byte of that record
 * corrupts the AEAD tag, so the peer MUST abort the handshake.
 */
static void forward_records(tcp::socket& src, tcp::socket& dst, bool corrupt_flight)
{
    std::vector<unsigned char> buf(65536);
    bool after_handshake = false;
    boost::system::error_code ec;
    for (;;) {
        std::size_t n = src.read_some(asio::buffer(buf), ec);
        if (ec) {
            break;
        }
        std::size_t off = 0u;
        while (off + 5u <= n) {
            std::size_t len = (static_cast<std::size_t>(buf[off + 3u]) << 8)
                              | static_cast<std::size_t>(buf[off + 4u]);
            if (off + 5u + len > n) {
                break;
            }
            if (corrupt_flight) {
                if (buf[off] == 22u) {
                    after_handshake = true;
                } else if (after_handshake && buf[off] == 23u) {
                    buf[off + 5u + len - 1u] ^= 0xFFu;
                    after_handshake = false;
                }
            }
            off += 5u + len;
        }
        TLS_DBG("fwd %zu bytes", n);
        asio::write(dst, asio::buffer(buf.data(), n), ec);
        if (ec) {
            break;
        }
    }
}

static int test_negative_tampered_flight()
{
    asio::io_context io;
    std::shared_ptr<ssl::context> sctx(new ssl::context(make_server_ctx()));

    unsigned short sport = 0u;
    std::thread srv([&]() {
        asio::io_context sio;
        tcp::acceptor acc(sio, tcp::endpoint(asio::ip::address_v4::loopback(), 0u));
        sport = acc.local_endpoint().port();
        tcp::socket ss = acc.accept();
        ssl::stream<tcp::socket> s(std::move(ss), *sctx);
        boost::system::error_code ec;
        s.handshake(ssl::stream_base::server, ec);
        if (!ec) {
            char b[64];
            std::size_t n = s.read_some(asio::buffer(b), ec);
            if (!ec) {
                s.write_some(asio::buffer(b, n), ec);
            }
            s.shutdown(ec);
        }
    });
    while (sport == 0u) {
        std::this_thread::yield();
    }

    tcp::acceptor macc(io, tcp::endpoint(asio::ip::address_v4::loopback(), 0u));
    unsigned short mport = macc.local_endpoint().port();
    tcp::socket front(io);
    aead::tls::stream<tcp::socket> c(io);
    c.lowest_layer().async_connect(
        tcp::endpoint(asio::ip::address_v4::loopback(), mport),
        [](boost::system::error_code) {});
    macc.async_accept(front, [](boost::system::error_code) {});
    io.run();

    tcp::socket back(io);
    back.connect(tcp::endpoint(asio::ip::address_v4::loopback(), sport));

    std::thread t1([&]() { forward_records(front, back, false); });
    std::thread t2([&]() { forward_records(back, front, true); });

    int hs = 0;
    int calls = 0;
    c.async_handshake(ssl::stream_base::client,
                      [&](boost::system::error_code e) {
                          ++calls;
                          hs = e.value();
                      });
    io.restart();
    io.run();
    CHECK(calls == 1);
    CHECK(hs != 0);

    boost::system::error_code sec;
    front.shutdown(tcp::socket::shutdown_both, sec);
    back.shutdown(tcp::socket::shutdown_both, sec);
    t1.join();
    t2.join();
    srv.join();
    return 0;
}

/* Inject a fatal alert (handshake_failure) immediately after the ServerHello
 * record, so the client processes it before the server's encrypted flight. */
static void forward_with_alert(tcp::socket& src, tcp::socket& dst)
{
    std::vector<unsigned char> buf(65536);
    bool sent_alert = false;
    boost::system::error_code ec;
    static const unsigned char alert[7] = { 0x15, 0x03, 0x03, 0x00,
                                            0x02, 0x02, 0x28 };
    for (;;) {
        std::size_t n = src.read_some(asio::buffer(buf), ec);
        if (ec) {
            break;
        }
        if (sent_alert) {
            asio::write(dst, asio::buffer(buf.data(), n), ec);
            if (ec) {
                break;
            }
            continue;
        }
        std::size_t off = 0u;
        while (off + 5u <= n) {
            std::size_t len = (static_cast<std::size_t>(buf[off + 3u]) << 8)
                              | static_cast<std::size_t>(buf[off + 4u]);
            if (off + 5u + len > n) {
                break;
            }
            asio::write(dst, asio::buffer(buf.data() + off, 5u + len), ec);
            if (ec) {
                break;
            }
            off += 5u + len;
            if (buf[off - 5u - len] == 22u) {
                asio::write(dst, asio::buffer(alert, sizeof(alert)), ec);
                sent_alert = true;
                break;
            }
        }
        if (ec) {
            break;
        }
        if (off < n) {
            asio::write(dst, asio::buffer(buf.data() + off, n - off), ec);
            if (ec) {
                break;
            }
        }
    }
}

static int test_negative_alert()
{
    asio::io_context io;
    std::shared_ptr<ssl::context> sctx(new ssl::context(make_server_ctx()));

    unsigned short sport = 0u;
    std::thread srv([&]() {
        asio::io_context sio;
        tcp::acceptor acc(sio, tcp::endpoint(asio::ip::address_v4::loopback(), 0u));
        sport = acc.local_endpoint().port();
        tcp::socket ss = acc.accept();
        ssl::stream<tcp::socket> s(std::move(ss), *sctx);
        boost::system::error_code ec;
        s.handshake(ssl::stream_base::server, ec);
    });
    while (sport == 0u) {
        std::this_thread::yield();
    }

    tcp::acceptor macc(io, tcp::endpoint(asio::ip::address_v4::loopback(), 0u));
    unsigned short mport = macc.local_endpoint().port();
    tcp::socket front(io);
    aead::tls::stream<tcp::socket> c(io);
    c.lowest_layer().async_connect(
        tcp::endpoint(asio::ip::address_v4::loopback(), mport),
        [](boost::system::error_code) {});
    macc.async_accept(front, [](boost::system::error_code) {});
    io.run();

    tcp::socket back(io);
    back.connect(tcp::endpoint(asio::ip::address_v4::loopback(), sport));

    std::thread t1([&]() { forward_records(front, back, false); });
    std::thread t2([&]() { forward_with_alert(back, front); });

    int hs = 0;
    c.async_handshake(ssl::stream_base::client,
                      [&](boost::system::error_code e) { hs = e.value(); });
    io.restart();
    io.run();
    CHECK(hs != 0);

    boost::system::error_code sec;
    front.shutdown(tcp::socket::shutdown_both, sec);
    back.shutdown(tcp::socket::shutdown_both, sec);
    t1.join();
    t2.join();
    srv.join();
    return 0;
}

/* ------------------------------------------------------------------ */
/* Handler contract                                                    */
/* ------------------------------------------------------------------ */

static int test_handler_once()
{
    asio::io_context io;
    conn_pair p(io);
    std::shared_ptr<ssl::context> sctx(new ssl::context(make_server_ctx()));
    aead::tls::stream<tcp::socket> c(std::move(p.client));
    ssl::stream<tcp::socket> s(std::move(p.server), *sctx);

    int hs_calls = 0;
    int rd_calls = 0;
    int wr_calls = 0;
    c.async_handshake(ssl::stream_base::client,
                      [&](boost::system::error_code) { ++hs_calls; });
    s.async_handshake(ssl::stream_base::server,
                      [](boost::system::error_code) {});
    io.run();
    CHECK(hs_calls == 1);

    const char msg[] = "once\n";
    std::vector<char> sbuf(16);
    std::size_t sn = 0;
    c.async_write_some(asio::buffer(msg, sizeof(msg) - 1u),
                       [&](boost::system::error_code, std::size_t) { ++wr_calls; });
    s.async_read_some(asio::buffer(sbuf),
                      [&](boost::system::error_code, std::size_t n) { sn = n; });
    io.restart();
    io.run();
    CHECK(wr_calls == 1);
    CHECK(sn == sizeof(msg) - 1u);

    std::vector<char> cbuf(16);
    s.async_write_some(asio::buffer(sbuf.data(), sn),
                       [](boost::system::error_code, std::size_t) {});
    c.async_read_some(asio::buffer(cbuf),
                      [&](boost::system::error_code, std::size_t) { ++rd_calls; });
    io.restart();
    io.run();
    CHECK(rd_calls == 1);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Concurrent read + write (one outstanding each)                      */
/* ------------------------------------------------------------------ */

/*
 * A conforming TLS stream must allow one outstanding read and one
 * outstanding write at the same time.  The read is made to block (the server
 * sends nothing) and the write must still complete exactly once with the full
 * payload; then the server echoes and the read completes exactly once.
 */
static int test_concurrent_read_write()
{
    asio::io_context io;
    conn_pair p(io);
    std::shared_ptr<ssl::context> sctx(new ssl::context(make_server_ctx()));
    aead::tls::stream<tcp::socket> c(std::move(p.client));
    ssl::stream<tcp::socket> s(std::move(p.server), *sctx);

    int hs = -1;
    c.async_handshake(ssl::stream_base::client,
                      [&](boost::system::error_code e) { hs = e.value(); });
    s.async_handshake(ssl::stream_base::server,
                      [](boost::system::error_code) {});
    io.run();
    CHECK(hs == 0);

    const std::string payload = "concurrent read+write payload\n";
    std::vector<char> rbuf(payload.size() + 16);
    int rd_calls = 0;
    int wr_calls = 0;
    int wr_ec = -1;
    int rd_ec = -1;
    std::size_t wr_n = 0;
    std::size_t rd_n = 0;

    c.async_read_some(asio::buffer(rbuf),
                      [&](boost::system::error_code e, std::size_t n) {
                          ++rd_calls;
                          rd_ec = e.value();
                          rd_n = n;
                      });
    c.async_write_some(asio::buffer(payload),
                       [&](boost::system::error_code e, std::size_t n) {
                           ++wr_calls;
                           wr_ec = e.value();
                           wr_n = n;
                       });

    asio::steady_timer t(io);
    t.expires_after(std::chrono::milliseconds(300));
    t.async_wait([&](boost::system::error_code) { io.stop(); });
    io.restart();
    io.run();

    /* The write must have completed while the read was still pending. */
    CHECK(wr_calls == 1);
    CHECK(wr_ec == 0);
    CHECK(wr_n == payload.size());
    /* The read must NOT have completed before the peer sent data. */
    CHECK(rd_calls == 0);

    s.async_read_some(asio::buffer(rbuf.data(), payload.size()),
                      [](boost::system::error_code, std::size_t) {});
    s.async_write_some(asio::buffer(payload),
                       [](boost::system::error_code, std::size_t) {});
    asio::steady_timer t2(io);
    t2.expires_after(std::chrono::milliseconds(300));
    t2.async_wait([&](boost::system::error_code) { io.stop(); });
    io.restart();
    io.run();

    CHECK(rd_calls == 1);
    CHECK(rd_ec == 0);
    CHECK(rd_n == payload.size());
    CHECK(std::memcmp(rbuf.data(), payload.data(), payload.size()) == 0);
    return 0;
}

/* ------------------------------------------------------------------ */
/* CertificateVerify signature verification (F4)                      */
/* ------------------------------------------------------------------ */

/*
 * With set_verify_signature(true) the client must actually verify the
 * server's CertificateVerify signature: a real OpenSSL server flight is
 * accepted (valid signature), so the handshake completes.
 */
static int test_verify_signature_enabled()
{
    asio::io_context io;
    conn_pair p(io);
    std::shared_ptr<ssl::context> sctx(new ssl::context(make_server_ctx()));
    aead::tls::stream<tcp::socket> c(std::move(p.client));
    c.set_verify_signature(true);
    ssl::stream<tcp::socket> s(std::move(p.server), *sctx);

    int ch = -1;
    int calls = 0;
    c.async_handshake(ssl::stream_base::client,
                      [&](boost::system::error_code e) {
                          ++calls;
                          ch = e.value();
                          if (e) {
                              std::fprintf(stderr, "verify hs: %s\n",
                                           e.message().c_str());
                          }
                      });
    s.async_handshake(ssl::stream_base::server,
                      [](boost::system::error_code) {});
    io.run();
    CHECK(ch == 0);
    CHECK(calls == 1);
    return 0;
}

/* ------------------------------------------------------------------ */
/* openssl s_server (optional; skipped when the CLI is absent)         */
/* ------------------------------------------------------------------ */

/* Write the embedded DER fixture as a PEM file for the openssl CLI. */
static bool write_pem_fixture(const char* path)
{
    const unsigned char* p = aead_tls_test_cert_der;
    X509* cert = d2i_X509(0, &p, AEAD_TLS_TEST_CERT_DER_LEN);
    const unsigned char* q = aead_tls_test_key_der;
    EVP_PKEY* pk = d2i_PrivateKey(EVP_PKEY_EC, 0, &q,
                                  AEAD_TLS_TEST_KEY_DER_LEN);
    if (cert == 0 || pk == 0) {
        X509_free(cert);
        EVP_PKEY_free(pk);
        return false;
    }
    FILE* f = std::fopen(path, "w");
    if (f == 0) {
        X509_free(cert);
        EVP_PKEY_free(pk);
        return false;
    }
    PEM_write_X509(f, cert);
    PEM_write_PrivateKey(f, pk, 0, 0, 0, 0, 0);
    std::fclose(f);
    X509_free(cert);
    EVP_PKEY_free(pk);
    return true;
}

static int test_openssl_s_server()
{
    const char* fixture = "aead_tls_fixture.pem";
    const char* port = "45678";
    if (!write_pem_fixture(fixture)) {
        std::fprintf(stderr, "openssl s_server fixture unavailable, skipped\n");
        return 0;
    }
    std::string cmd = "openssl s_server -accept 127.0.0.1:";
    cmd += port;
    cmd += " -cert ";
    cmd += fixture;
    cmd += " -key ";
    cmd += fixture;
    cmd += " -tls1_3 -rev -naccept 1 > /dev/null 2>&1 &";
    int rc = std::system(cmd.c_str());
    if (rc != 0) {
        std::remove(fixture);
        std::fprintf(stderr, "openssl s_server unavailable, skipped\n");
        return 0;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(800));

    asio::io_context io;
    aead::tls::stream<tcp::socket> c(io);
    boost::system::error_code ec;
    c.lowest_layer().connect(
        tcp::endpoint(asio::ip::address::from_string("127.0.0.1"),
                      static_cast<unsigned short>(std::atoi(port))), ec);
    if (ec) {
        std::fprintf(stderr, "openssl s_server connect: %s\n",
                     ec.message().c_str());
    }
    CHECK(!ec);
    int hs = -1;
    c.async_handshake(ssl::stream_base::client,
                      [&](boost::system::error_code e) {
                          hs = e.value();
                          if (e) {
                              std::fprintf(stderr, "openssl_s_server hs: %s\n",
                                           e.message().c_str());
                          }
                      });
    io.run();
    CHECK(hs == 0);

    const std::string payload = "hello aead\n";
    std::size_t cn = 0;
    c.async_write_some(asio::buffer(payload),
                       [&](boost::system::error_code, std::size_t n) { cn = n; });
    io.restart();
    io.run();
    CHECK(cn == payload.size());

    std::vector<char> cbuf(payload.size() + 16);
    std::size_t crn = 0;
    c.async_read_some(asio::buffer(cbuf),
                      [&](boost::system::error_code, std::size_t n) { crn = n; });
    io.restart();
    io.run();
    CHECK(crn == payload.size());
    /* -rev echoes the received text reversed; the length must be identical. */
    CHECK(crn == payload.size());
    std::remove(fixture);
    return 0;
}

int main(int argc, char** argv)
{
    const char* filter = (argc > 1) ? argv[1] : "";
    struct { const char* name; int (*fn)(); } tests[] = {
        { "client_vs_asio_server", test_client_vs_asio_server },
        { "asio_client_vs_server", test_asio_client_vs_server },
        { "negative_tampered_flight", test_negative_tampered_flight },
        { "negative_alert", test_negative_alert },
        { "handler_once", test_handler_once },
        { "concurrent_read_write", test_concurrent_read_write },
        { "verify_signature_enabled", test_verify_signature_enabled },
        { "openssl_s_server", test_openssl_s_server },
    };

    for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); ++i) {
        int before = g_fail;
        if (*filter != '\0' && std::strcmp(filter, tests[i].name) != 0) {
            continue;
        }
        std::fprintf(stderr, "start %s\n", tests[i].name);
        std::fflush(stderr);
        int rc = tests[i].fn();
        std::fprintf(stderr, "[%s] %s\n", rc == 0 && g_fail == before ? " OK " : "FAIL",
                     tests[i].name);
        std::fflush(stderr);
        if (rc != 0 && g_fail == before) {
            ++g_fail;
        }
    }
    std::printf("checks=%d failures=%d\n", g_checks, g_fail);
    return g_fail == 0 ? 0 : 1;
}
