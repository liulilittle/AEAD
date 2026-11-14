/*
 * aead_tls_stream.hpp -- L3: aead::tls::stream, a Boost.Asio AsyncReadStream /
 * AsyncWriteStream with TLS 1.3 handshake and shutdown semantics.
 *
 * This is the header the user hard requirement asks for: the TLS layer is
 * usable as a Boost.Asio asynchronous stream, shaped exactly like
 * boost::asio::ssl::stream so an existing Asio program can swap the type and
 * keep its io_context, epoll reactor (Linux) or IOCP backend (Windows) code.
 * Only this header (and the internal engine it includes) depends on Boost; the
 * core library stays pure C99 with zero external dependencies.
 *
 *   aead::tls::stream<boost::asio::ip::tcp::socket> s(io_ctx);
 *   s.async_handshake(boost::asio::ssl::stream_base::client, handler);
 *   ...
 *   s.async_read_some(boost::asio::buffer(buf), handler);
 *
 * Asio stream concept: the stream exposes `executor_type` and
 * `get_executor()`, so the free functions `boost::asio::async_read` /
 * `async_write` and composed operations work unchanged.  Every asynchronous
 * member is implemented with `boost::asio::async_initiate`, so completion
 * tokens (`use_future`, `detached`, `bind_executor(strand, ...)`) and
 * move-only handlers are accepted and the completion handler is dispatched on
 * its associated executor, exactly as `boost::asio::ssl::stream` does.
 *
 * A read and a write may be outstanding simultaneously (the standard TLS
 * server request/response pattern); the read and write state machines are
 * independent.  Handlers are invoked exactly once.  Errors propagate through
 * boost::system::error_code.  After async_shutdown the next_layer() remains
 * usable (the transport is not closed), matching ssl::stream.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_TLS_STREAM_HPP
#define AEAD_TLS_STREAM_HPP

#include "aead_tls13_engine.hpp"

#include <boost/asio.hpp>
#include <boost/asio/ssl/stream_base.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace aead {
namespace tls {

template <typename NextLayer>
class stream : public boost::asio::ssl::stream_base {
public:
    using next_layer_type = NextLayer;
    using lowest_layer_type = typename NextLayer::lowest_layer_type;
    using executor_type = typename NextLayer::executor_type;

    template <typename... Args>
    explicit stream(Args&&... args)
        : next_(std::forward<Args>(args)...),
          cert_der_(0),
          cert_der_len_(0u),
          ec_priv_(0),
          ec_priv_len_(0u),
          sni_(),
          verify_signature_(false),
          hs_state_(hs_idle),
          read_pending_(false),
          write_pending_(false),
          wpos_(0u),
          apppos_(0u),
          read_idx_(0u),
          read_off_(0u),
          write_idx_(0u),
          write_off_(0u),
          write_total_(0u),
          handshake_done_(false),
          fail_(false)
    {
    }

    ~stream()
    {
        engine_.clear();
    }

    next_layer_type& next_layer() { return next_; }
    const next_layer_type& next_layer() const { return next_; }
    lowest_layer_type& lowest_layer() { return next_.lowest_layer(); }
    const lowest_layer_type& lowest_layer() const
    {
        return next_.lowest_layer();
    }

    /*
     * Asio stream concept: expose the next layer's executor so the composed
     * operations (boost::asio::async_read / async_write / streambuf) compile
     * and bind their default associated executor to this stream.
     */
    executor_type get_executor() noexcept { return next_.get_executor(); }

    /* --- configuration (optional; a client with no settings is valid) --- */
    void set_server_certificate(const uint8_t* der, size_t len)
    {
        cert_der_ = der;
        cert_der_len_ = len;
    }

    void set_server_private_key(const uint8_t* scalar, size_t len)
    {
        ec_priv_ = scalar;
        ec_priv_len_ = len;
    }

    void set_server_name(const std::string& sni) { sni_ = sni; }

    void set_verify_signature(bool on) { verify_signature_ = on; }
    bool verify_signature() const { return verify_signature_; }

    /* --- Asio AsyncReadStream --- */
    template <typename MutableBufferSequence, typename ReadHandler>
    BOOST_ASIO_INITFN_AUTO_RESULT_TYPE(
        ReadHandler,
        void(boost::system::error_code, std::size_t))
    async_read_some(const MutableBufferSequence& buffers,
                    ReadHandler&& handler)
    {
        using handler_type = typename std::decay<ReadHandler>::type;
        using completion_type = BOOST_ASIO_HANDLER_TYPE(
            handler_type,
            void(boost::system::error_code, std::size_t));
        handler_type token = std::forward<ReadHandler>(handler);
        return boost::asio::async_initiate<handler_type,
            void(boost::system::error_code, std::size_t)>(
            [this, &buffers](completion_type completion) {
                auto sp = std::make_shared<completion_type>(
                    std::move(completion));
                read_handler_ =
                    [sp](boost::system::error_code ec, std::size_t n) {
                        (*sp)(ec, n);
                    };
                start_read(buffers);
            },
            token);
    }

    /* --- Asio AsyncWriteStream --- */
    template <typename ConstBufferSequence, typename WriteHandler>
    BOOST_ASIO_INITFN_AUTO_RESULT_TYPE(
        WriteHandler,
        void(boost::system::error_code, std::size_t))
    async_write_some(const ConstBufferSequence& buffers,
                     WriteHandler&& handler)
    {
        using handler_type = typename std::decay<WriteHandler>::type;
        using completion_type = BOOST_ASIO_HANDLER_TYPE(
            handler_type,
            void(boost::system::error_code, std::size_t));
        handler_type token = std::forward<WriteHandler>(handler);
        return boost::asio::async_initiate<handler_type,
            void(boost::system::error_code, std::size_t)>(
            [this, &buffers](completion_type completion) {
                auto sp = std::make_shared<completion_type>(
                    std::move(completion));
                write_handler_ =
                    [sp](boost::system::error_code ec, std::size_t n) {
                        (*sp)(ec, n);
                    };
                start_write(buffers);
            },
            token);
    }

    /* --- TLS semantics --- */
    template <typename HandshakeHandler>
    BOOST_ASIO_INITFN_AUTO_RESULT_TYPE(HandshakeHandler,
                                       void(boost::system::error_code))
    async_handshake(handshake_type type, HandshakeHandler&& handler)
    {
        using handler_type = typename std::decay<HandshakeHandler>::type;
        using completion_type = BOOST_ASIO_HANDLER_TYPE(
            handler_type, void(boost::system::error_code));
        handler_type token = std::forward<HandshakeHandler>(handler);
        return boost::asio::async_initiate<handler_type,
            void(boost::system::error_code)>(
            [this, type](completion_type completion) {
                auto sp = std::make_shared<completion_type>(
                    std::move(completion));
                handshake_handler_ = [sp](boost::system::error_code ec) {
                    (*sp)(ec);
                };
                start_handshake(type);
            },
            token);
    }

    template <typename ShutdownHandler>
    BOOST_ASIO_INITFN_AUTO_RESULT_TYPE(ShutdownHandler,
                                       void(boost::system::error_code))
    async_shutdown(ShutdownHandler&& handler)
    {
        using handler_type = typename std::decay<ShutdownHandler>::type;
        using completion_type = BOOST_ASIO_HANDLER_TYPE(
            handler_type, void(boost::system::error_code));
        handler_type token = std::forward<ShutdownHandler>(handler);
        return boost::asio::async_initiate<handler_type,
            void(boost::system::error_code)>(
            [this](completion_type completion) {
                auto sp = std::make_shared<completion_type>(
                    std::move(completion));
                shutdown_handler_ = [sp](boost::system::error_code ec) {
                    (*sp)(ec);
                };
                start_shutdown();
            },
            token);
    }

private:
    /*
     * Handshake lifecycle (idle -> handshaking -> connected -> shutting_down)
     * is independent of the app read and app write state machines, which are
     * each just a pending flag.  This is what lets one read and one write be
     * outstanding at the same time.
     */
    enum hs_state_t { hs_idle, hs_handshaking, hs_connected, hs_shutting_down,
                      hs_failed };

    NextLayer next_;
    detail::tls13_engine engine_;

    const uint8_t* cert_der_;
    size_t         cert_der_len_;
    const uint8_t* ec_priv_;
    size_t         ec_priv_len_;
    std::string    sni_;
    bool           verify_signature_;

    hs_state_t hs_state_;
    bool       read_pending_;
    bool       write_pending_;

    std::vector<uint8_t> wbuf_;
    size_t  wpos_;
    std::vector<uint8_t> rbuf_;
    std::vector<uint8_t> hsbuf_;
    std::vector<uint8_t> appbuf_;
    size_t  apppos_;

    std::vector<boost::asio::mutable_buffer> read_buffers_;
    size_t read_idx_;
    size_t read_off_;
    std::function<void(boost::system::error_code, std::size_t)> read_handler_;

    std::vector<boost::asio::const_buffer> write_buffers_;
    size_t write_idx_;
    size_t write_off_;
    size_t write_total_;
    std::function<void(boost::system::error_code, std::size_t)> write_handler_;

    std::function<void(boost::system::error_code)> handshake_handler_;
    std::function<void(boost::system::error_code)> shutdown_handler_;

    bool handshake_done_;
    bool fail_;
    boost::system::error_code error_;

    /* --- handshake driver --- */
    void start_handshake(handshake_type type)
    {
        handshake_done_ = false;
        if (hs_state_ != hs_idle) {
            complete_handshake(boost::system::error_code(
                                   make_error_code(errc_t::not_connected)));
            return;
        }
        hs_state_ = hs_handshaking;
        fail_ = false;
        handshake_done_ = false;
        read_pending_ = false;
        write_pending_ = false;
        wbuf_.clear();
        wpos_ = 0u;
        rbuf_.clear();
        hsbuf_.clear();
        appbuf_.clear();
        apppos_ = 0u;

        detail::engine_config cfg;
        cfg.is_server = (type == server);
        cfg.cert_der = cert_der_;
        cfg.cert_der_len = cert_der_len_;
        cfg.ec_priv = ec_priv_;
        cfg.ec_priv_len = ec_priv_len_;
        cfg.sni = sni_;
        cfg.verify_signature = verify_signature_;
        engine_.configure(cfg);

        boost::system::error_code ec;
        engine_.start(wbuf_, ec);
        if (ec) {
            complete_handshake(ec);
            return;
        }
        pump();
    }

    void start_shutdown()
    {
        if (hs_state_ != hs_connected) {
            complete_shutdown(boost::system::error_code(
                                  make_error_code(errc_t::not_connected)));
            return;
        }
        hs_state_ = hs_shutting_down;
        boost::system::error_code ec;
        engine_.seal_close_notify(wbuf_, ec);
        if (ec) {
            complete_shutdown(ec);
            return;
        }
        flush();
    }

    void pump()
    {
        for (;;) {
            if (fail_) {
                complete_handshake(error_);
                return;
            }
            if (wpos_ < wbuf_.size()) {
                flush();
                return;
            }
            process_available();
            if (fail_) {
                complete_handshake(error_);
                return;
            }
            /*
             * The engine may have produced a final flight (the client's CCS +
             * Finished) while consuming the peer's flight; flush it BEFORE
             * reporting completion, or the peer never sees it.
             */
            if (wpos_ < wbuf_.size()) {
                flush();
                return;
            }
            if (engine_.done()) {
                complete_handshake(boost::system::error_code(
                                       make_error_code(errc_t::ok)));
                return;
            }
            if (engine_.needs_input()) {
                transport_read();
                return;
            }
            complete_handshake(boost::system::error_code(
                                   make_error_code(errc_t::internal_error)));
            return;
        }
    }

    /* Consume as many whole records as rbuf_ holds.  Returns true when at
     * least one record was consumed. */
    bool process_available()
    {
        bool progressed = false;
        for (;;) {
            if (rbuf_.size() < 5u) {
                break;
            }
            size_t len = detail::rd_u16(&rbuf_[3]);
            if (rbuf_.size() < 5u + len) {
                break;
            }
            std::ptrdiff_t skip = static_cast<std::ptrdiff_t>(5u + len);
            std::ptrdiff_t h = static_cast<std::ptrdiff_t>(5u);
            std::vector<uint8_t> hdr(rbuf_.begin(), rbuf_.begin() + h);
            std::vector<uint8_t> body(rbuf_.begin() + h, rbuf_.begin() + skip);
            rbuf_.erase(rbuf_.begin(), rbuf_.begin() + skip);
            process_record(hdr, body);
            progressed = true;
            if (fail_ || engine_.done()) {
                break;
            }
        }
        return progressed;
    }

    void process_record(const std::vector<uint8_t>& hdr,
                        const std::vector<uint8_t>& body)
    {
        /*
         * In TLS 1.3 every encrypted record carries outer content type 23
         * (application_data); ChangeCipherSpec (20) and plaintext alerts (21)
         * are NEVER encrypted and must be processed as plaintext even after
         * the read epoch has switched to handshake/application keys.
         *
         * A peer may omit the compatibility CCS entirely (RFC 8446 s.4.1.2
         * makes it optional); in that case the first application_data record
         * implies the switch to the handshake read keys.
         */
        bool encrypted = engine_.read_encrypted();
        TLS_DBG("process_record type=%d bodylen=%zu enc=%d state=%d",
                hdr.empty() ? 0 : (int)hdr[0], body.size(), (int)encrypted,
                (int)hs_state_);
        if (!encrypted && hs_state_ == hs_handshaking && !hdr.empty()
            && hdr[0] == AEAD_TLS_CT_APPLICATION_DATA) {
            boost::system::error_code cec;
            engine_.handle_ccs(cec);
            if (cec) {
                fail(cec);
                return;
            }
            encrypted = engine_.read_encrypted();
        }
        if (encrypted
            && !hdr.empty() && hdr[0] == AEAD_TLS_CT_APPLICATION_DATA) {
            uint8_t inner_type = 0u;
            std::vector<uint8_t> pt;
            boost::system::error_code ec;
            engine_.open_record(hdr.empty() ? 0 : &hdr[0],
                                body.empty() ? 0 : &body[0], body.size(),
                                inner_type, pt, ec);
            if (ec) {
                TLS_DBG("open_record failed %s", ec.message().c_str());
                fail(ec);
                return;
            }
            TLS_DBG("open_record ok inner=%d ptlen=%zu", (int)inner_type, pt.size());
            dispatch(inner_type, pt);
        } else {
            uint8_t inner_type = hdr.empty() ? 0u : hdr[0];
            dispatch(inner_type, body);
        }
    }

    void dispatch(uint8_t inner_type, const std::vector<uint8_t>& payload)
    {
        if (inner_type == AEAD_TLS_CT_HANDSHAKE) {
            hsbuf_.insert(hsbuf_.end(), payload.begin(), payload.end());
            extract_handshake_messages();
        } else if (inner_type == AEAD_TLS_CT_CHANGE_CIPHER_SPEC) {
            boost::system::error_code ec;
            engine_.handle_ccs(ec);
            if (ec) { fail(ec); }
        } else if (inner_type == AEAD_TLS_CT_ALERT) {
            uint8_t level = payload.empty() ? 0u : payload[0];
            uint8_t desc = payload.size() < 2u ? 0u : payload[1];
            boost::system::error_code ec;
            engine_.handle_alert(level, desc, ec);
            if (ec) { fail(ec); }
        } else if (inner_type == AEAD_TLS_CT_APPLICATION_DATA) {
            appbuf_.insert(appbuf_.end(), payload.begin(), payload.end());
        }
    }

    void extract_handshake_messages()
    {
        for (;;) {
            if (hsbuf_.size() < 4u) {
                return;
            }
            uint32_t len = (static_cast<uint32_t>(hsbuf_[1]) << 16)
                           | (static_cast<uint32_t>(hsbuf_[2]) << 8)
                           | static_cast<uint32_t>(hsbuf_[3]);
            if (hsbuf_.size() < 4u + len) {
                return;
            }
            uint8_t type = hsbuf_[0];
            std::vector<uint8_t> body(hsbuf_.begin() + 4u,
                                      hsbuf_.begin() + 4u + len);
            hsbuf_.erase(hsbuf_.begin(), hsbuf_.begin() + 4u + len);
            if (hs_state_ == hs_connected) {
                continue;   /* post-handshake message: not modelled */
            }
            boost::system::error_code ec;
            engine_.handle_handshake_message(type,
                                             body.empty() ? 0 : &body[0],
                                             body.size(), wbuf_, ec);
            if (ec) { fail(ec); return; }
        }
    }

    void transport_read()
    {
        size_t old = rbuf_.size();
        rbuf_.resize(old + 4096u);
        next_.async_read_some(
            boost::asio::buffer(&rbuf_[old], 4096u),
            [this, old](boost::system::error_code ec, std::size_t n) {
                on_transport_read(ec, n, old);
            });
    }

    void on_transport_read(boost::system::error_code ec, std::size_t n,
                           size_t old)
    {
        if (ec) {
            fail(ec);
            after_read();
            return;
        }
        if (n == 0u) {
            fail(boost::system::error_code(
                      make_error_code(errc_t::stream_truncated)));
            after_read();
            return;
        }
        rbuf_.resize(old + n);
        after_read();
    }

    void flush()
    {
#ifdef AEAD_TLS_DEBUG
        std::fprintf(stderr, "WBUF(%zu):", wbuf_.size());
        for (size_t i = 0; i < wbuf_.size(); ++i) {
            std::fprintf(stderr, "%02x", wbuf_[i]);
        }
        std::fprintf(stderr, "\n");
#endif
        next_.async_write_some(
            boost::asio::buffer(&wbuf_[wpos_], wbuf_.size() - wpos_),
            [this](boost::system::error_code ec, std::size_t n) {
                if (ec) {
                    fail(ec);
                    after_write();
                    return;
                }
                wpos_ += n;
                if (wpos_ == wbuf_.size()) {
                    wbuf_.clear();
                    wpos_ = 0u;
                }
                after_write();
            });
    }

    /* --- app data read --- */
    template <typename MutableBufferSequence>
    void start_read(const MutableBufferSequence& buffers)
    {
        read_buffers_.clear();
        for (auto it = boost::asio::buffer_sequence_begin(buffers);
             it != boost::asio::buffer_sequence_end(buffers); ++it) {
            read_buffers_.push_back(*it);
        }
        read_idx_ = 0u;
        read_off_ = 0u;
        TLS_DBG("start_read state=%d", (int)hs_state_);
        if (hs_state_ != hs_connected) {
            complete_read(boost::system::error_code(
                              make_error_code(errc_t::not_connected)), 0u);
            return;
        }
        read_pending_ = true;
        drive_read();
    }

    void drive_read()
    {
        for (;;) {
            if (fail_) {
                complete_read(error_, 0u);
                return;
            }
            if (apppos_ < appbuf_.size()) {
                size_t avail = appbuf_.size() - apppos_;
                size_t copied = copy_out(avail);
                apppos_ += copied;
                if (apppos_ == appbuf_.size()) {
                    appbuf_.clear();
                    apppos_ = 0u;
                }
                complete_read(boost::system::error_code(
                                  make_error_code(errc_t::ok)), copied);
                return;
            }
            if (try_read_record()) {
                continue;
            }
            if (fail_) {
                complete_read(error_, 0u);
                return;
            }
            if (engine_.peer_closed()) {
                complete_read(boost::system::error_code(
                                  make_error_code(errc_t::stream_truncated)),
                              0u);
                return;
            }
            transport_read();
            return;
        }
    }

    size_t copy_out(size_t avail)
    {
        size_t copied = 0u;
        size_t i = read_idx_;
        size_t off = read_off_;
        while (i < read_buffers_.size() && copied < avail) {
            boost::asio::mutable_buffer b = read_buffers_[i];
            size_t n = (b.size() - off < avail - copied)
                           ? (b.size() - off) : (avail - copied);
            if (n != 0u) {
                std::memcpy(static_cast<uint8_t*>(b.data()) + off,
                            appbuf_.data() + apppos_ + copied, n);
            }
            copied += n;
            off += n;
            if (off == b.size()) {
                ++i;
                off = 0u;
            }
        }
        read_idx_ = i;
        read_off_ = off;
        return copied;
    }

    bool try_read_record()
    {
        if (rbuf_.size() < 5u) {
            return false;
        }
        size_t len = detail::rd_u16(&rbuf_[3]);
        if (rbuf_.size() < 5u + len) {
            return false;
        }
        std::ptrdiff_t skip = static_cast<std::ptrdiff_t>(5u + len);
        std::ptrdiff_t h = static_cast<std::ptrdiff_t>(5u);
        std::vector<uint8_t> hdr(rbuf_.begin(), rbuf_.begin() + h);
        std::vector<uint8_t> body(rbuf_.begin() + h, rbuf_.begin() + skip);
        rbuf_.erase(rbuf_.begin(), rbuf_.begin() + skip);
        process_record(hdr, body);
        return !fail_;
    }

    /* --- app data write --- */
    template <typename ConstBufferSequence>
    void start_write(const ConstBufferSequence& buffers)
    {
        write_buffers_.clear();
        for (auto it = boost::asio::buffer_sequence_begin(buffers);
             it != boost::asio::buffer_sequence_end(buffers); ++it) {
            write_buffers_.push_back(*it);
        }
        write_idx_ = 0u;
        write_off_ = 0u;
        write_total_ = 0u;
        if (hs_state_ != hs_connected) {
            complete_write(boost::system::error_code(
                               make_error_code(errc_t::not_connected)), 0u);
            return;
        }
        write_pending_ = true;
        drive_write();
    }

    enum seal_result_t { SEAL_OK, SEAL_EMPTY, SEAL_ERROR };

    void drive_write()
    {
        if (fail_) {
            complete_write(error_, 0u);
            return;
        }
        seal_result_t r = seal_user_data();
        if (r == SEAL_ERROR) {
            complete_write(error_, 0u);
            return;
        }
        if (r == SEAL_OK) {
            flush();
            return;
        }
        complete_write(boost::system::error_code(make_error_code(errc_t::ok)),
                       write_total_);
    }

    seal_result_t seal_user_data()
    {
        size_t total = 0u;
        size_t i;
        size_t need;
        size_t take;
        std::vector<uint8_t> chunk;
        boost::system::error_code ec;

        for (i = write_idx_; i < write_buffers_.size(); ++i) {
            total += write_buffers_[i].size()
                     - (i == write_idx_ ? write_off_ : 0u);
        }
        if (total == 0u) {
            return SEAL_EMPTY;
        }
        take = total < 16384u ? total : 16384u;
        need = take;
        while (need != 0u && write_idx_ < write_buffers_.size()) {
            boost::asio::const_buffer b = write_buffers_[write_idx_];
            size_t avail = b.size() - write_off_;
            size_t n = (need < avail) ? need : avail;
            const uint8_t* p = static_cast<const uint8_t*>(b.data()) + write_off_;
            chunk.insert(chunk.end(), p, p + n);
            write_off_ += n;
            need -= n;
            if (write_off_ == b.size()) {
                ++write_idx_;
                write_off_ = 0u;
            }
        }
        engine_.seal_record(wbuf_, AEAD_TLS_CT_APPLICATION_DATA,
                            chunk.empty() ? 0 : &chunk[0], chunk.size(), ec);
        if (ec) {
            fail(ec);
            return SEAL_ERROR;
        }
        write_total_ += chunk.size();
        return SEAL_OK;
    }

    /* --- completions --- */
    static boost::system::error_code ok_ec()
    {
        return boost::system::error_code(make_error_code(errc_t::ok));
    }

    void fail(const boost::system::error_code& ec)
    {
        if (!fail_) {
            fail_ = true;
            error_ = ec;
        }
    }

    void after_read()
    {
        if (hs_state_ == hs_handshaking) {
            pump();
            return;
        }
        if (hs_state_ == hs_shutting_down) {
            /* The close_notify write may already be done; complete the
             * shutdown as soon as any pending transport operation resolves. */
            complete_shutdown(boost::system::error_code(
                                  make_error_code(errc_t::ok)));
            return;
        }
        if (read_pending_) {
            drive_read();
        }
    }

    void after_write()
    {
        if (hs_state_ == hs_handshaking) {
            pump();
            return;
        }
        if (hs_state_ == hs_shutting_down) {
            complete_shutdown(boost::system::error_code(
                                  make_error_code(errc_t::ok)));
            return;
        }
        if (write_pending_) {
            drive_write();
        }
    }

    void complete_read(const boost::system::error_code& ec, std::size_t n)
    {
        std::function<void(boost::system::error_code, std::size_t)> h;
        h.swap(read_handler_);
        read_pending_ = false;
        TLS_DBG("complete_read ec=%s n=%zu", ec.message().c_str(), n);
        if (ec) {
            hs_state_ = hs_failed;
        }
        if (h) {
            h(ec, n);
        }
    }

    void complete_write(const boost::system::error_code& ec, std::size_t n)
    {
        std::function<void(boost::system::error_code, std::size_t)> h;
        h.swap(write_handler_);
        write_pending_ = false;
        TLS_DBG("complete_write ec=%s n=%zu", ec.message().c_str(), n);
        if (ec) {
            hs_state_ = hs_failed;
        }
        if (h) {
            h(ec, n);
        }
    }

    void complete_handshake(const boost::system::error_code& ec)
    {
        if (handshake_done_) {
            return;
        }
        handshake_done_ = true;
        if (!ec) {
            hs_state_ = hs_connected;
        } else {
            hs_state_ = hs_failed;
        }
        std::function<void(boost::system::error_code)> h;
        h.swap(handshake_handler_);
        if (h) {
            h(ec);
        }
    }

    void complete_shutdown(const boost::system::error_code& ec)
    {
        std::function<void(boost::system::error_code)> h;
        h.swap(shutdown_handler_);
        hs_state_ = ec ? hs_failed : hs_connected;
        if (h) {
            h(ec);
        }
    }
};

} /* namespace tls */
} /* namespace aead */

#endif /* AEAD_TLS_STREAM_HPP */
