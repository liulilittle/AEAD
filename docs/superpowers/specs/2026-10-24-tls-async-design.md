# TLS 实现支持 Boost.Asio 集成 + EPOLL/ET + IOCP 设计

状态：**已定案（用户硬需求，2026-10-24）**。批准前不进入实现。

## 0. 需求（用户原话）

> TLS实现必须是支持 BOOST::ASIO后面集成，EPOLL+ET、iocp易于集成。
> 这是TLS部分的最基础要求。

硬约束：
1. TLS 层必须能作为 Boost.Asio 的异步流使用（与 `boost::asio::ssl::stream` 同形，可直接替换）。
2. 底层异步传输必须易于对接 **EPOLL + ET**（Linux）与 **IOCP**（Windows）。
3. 不破坏既有 208 函数契约（只新增）；核心仍为纯 C99、零外部依赖（Boost 仅为可选 header-only 适配层）。

## 1. 现状（已实测）

- `src/` 下**无任何** socket/async/epoll/iocp/asio 代码（grep 全空）。
- 已有：TLS 套件注册表（356 IANA）、记录层 `aead_tls_record_{init,seal,open,clear}`、TLS1.3/1.2 PRF 与 key schedule（`aead_tls13_*`、`aead_tls12_prf`）。
- 环境：Boost **1.83**（`/usr/include/boost/asio.hpp`、`asio/ssl.hpp` 存在）；WSL2 + Windows(MSVC)。
- 消费者 `F:\tctp` 有 `tls_listener.{hpp,cpp}`（自建 TLS 监听），需要可被 Asio 集成。

## 2. 架构（三层，严格隔离）

```
+---------------------------------------------------------------+
| L3  aead::tls::stream<NextLayer>   (header-only C++, 可选)    |
|     Asio AsyncReadStream/AsyncWriteStream + handshake/shutdown|
+---------------------------------------------------------------+
              | 调用（纯内存，无 I/O）
+---------------------------------------------------------------+
| L2  aead_tls_record_*  (已有) + aead_tls_handshake_* (新)      |
|     握手状态机：输入收到的消息 -> 输出待发消息 + 状态转移       |
+---------------------------------------------------------------+
              | 字节级
+---------------------------------------------------------------+
| L1  现有对称/AEAD/摘要/HMAC/HKDF/ECC/RSA 原语                  |
+---------------------------------------------------------------+
```

**L3 是唯一与 Boost/OS 相关的层**，且 header-only、可被裁剪（不 include 即不依赖 Boost）。L1/L2 保持纯 C99、零依赖。

## 3. 接口

### 3.1 L2 握手状态机（纯 C99，传输无关）

```c
typedef enum aead_tls_hs_state { ... } aead_tls_hs_state;
typedef enum aead_tls_hs_event {          /* 状态机输出事件 */
    AEAD_TLS_HS_WANT_READ,                /* 需从对端读 */
    AEAD_TLS_HS_WANT_WRITE,               /* 需向对端写 out[] */
    AEAD_TLS_HS_DONE,                     /* 握手完成，进入记录层 */
    AEAD_TLS_HS_ERROR
} aead_tls_hs_event;

aead_status aead_tls_handshake_init(aead_tls_handshake *hs, role, version, suite, keys...);
aead_tls_hs_event aead_tls_handshake_step(aead_tls_handshake *hs,
                                          const uint8_t *in, size_t in_len,
                                          uint8_t *out, size_t *out_len);
/* 计算 Finished / verify_data；导出 exporter 密钥；维护 transcript hash */
```

- 输入/输出均为**完整 handshake 消息**（含 4 字节头），不做分段；由 L3 负责帧 I/O。
- 全部字节级对标 OpenSSL：RFC 8448（TLS1.3 1-RTT/0-RTT）、OpenSSL `SSL_export_keying_material`（TLS1.2 RFC 5705）。

### 3.2 L3 Asio 流（header-only C++11）

```cpp
namespace aead { namespace tls {

template <typename NextLayer>
class stream : public boost::asio::ssl::stream_base {   /* 或自有基类 */
public:
    using next_layer_type = NextLayer;
    using lowest_layer_type = typename NextLayer::lowest_layer_type;

    template <typename... Args> explicit stream(Args&&...);

    /* Asio 概念：AsyncReadStream / AsyncWriteStream */
    template <typename MutableBufferSequence, typename ReadHandler>
    void async_read_some(const MutableBufferSequence&, ReadHandler&&);

    template <typename ConstBufferSequence, typename WriteHandler>
    void async_write_some(const ConstBufferSequence&, WriteHandler&&);

    /* TLS 语义（对标 asio::ssl::stream） */
    template <typename HandshakeHandler>
    void async_handshake(boost::asio::ssl::stream_base::handshake_type, HandshakeHandler&&);

    template <typename ShutdownHandler>
    void async_shutdown(ShutdownHandler&&);

    NextLayer& next_layer(); lowest_layer_type& lowest_layer();
};

} }
```

- `stream<boost::asio::ip::tcp::socket>` 即可在 Asio `io_context` 上跑；底层 reactor 在 Linux 用 **epoll**、Windows 用 **IOCP**。
- 也接受任何满足 AsyncReadStream/AsyncWriteStream 的 NextLayer（含自写 epoll+ET socket）。

### 3.3 原始 epoll+ET / IOCP socket（可选，供非 Asio 集成）

```c
/* src/net/：非阻塞 socket 抽象，Linux 用 epoll+EPOLLET，Windows 用 IOCP */
aead_net_socket / aead_net_context / aead_net_accept / aead_net_connect
/* 满足与 Asio AsyncReadStream/AsyncWriteStream 等价的回调契约 */
```

- 只实现 TLS 集成所需的最小集（non-blocking read/write、边缘触发下的"读到 EAGAIN 为止"语义、完成回调）。
- 若消费者已用 Asio，可跳过此层。

## 4. 传输要求映射

| 平台 | 机制 | 本设计如何满足 |
|---|---|---|
| Linux | epoll + ET | Asio `epoll_reactor`；或 L3.3 自写 `EPOLLET` 包装 |
| Windows | IOCP | Asio `io_context`（IOCP backend）；或 L3.3 自写 IOCP 完成端口 |
| 通用 | 非阻塞、回调驱动 | L3 流模板 + 完成处理契约 |

**不变量**：ET 模式下必须"循环读到 EAGAIN/写到手头无数据"，禁止半包即返回（否则丢事件）。

## 5. 测试与验收

1. **字节级对标**：RFC 8448 全向量（含 0-RTT）；TLS1.2 exporter 对 OpenSSL `SSL_export_keying_material` 双向一致。
2. **真实互操作**（Asio 集成硬门）：
   - `aead::tls::stream<asio::ip::tcp::socket>` 客户端 ↔ `openssl s_server`（或 `asio::ssl::stream` 服务端）完整握手 + 应用数据往返，字节一致。
   - 反向：`asio::ssl::stream` 客户端 ↔ 本库 TLS 服务端。
   - 负控制：篡改Finished 必须失败；错误 alert 必须触发。
3. **EPOLL+ET**：在 `asio::io_context` 上跑同一二进制，验证握手/收发正确（Asio 内部 epoll reactor）。
4. **IOCP**：MSVC 构建 + Windows 上运行同一互操作测试。
5. **回调契约**：`async_read_some` 的 handler 必须恰好调用一次；错误码传播正确；`async_shutdown` 后 `next_layer` 仍处于可用状态。
6. **C0/构建**：`-Wall -Wextra -Wpedantic -Werror`；`AEAD_BUILD_ASIO=OFF`（默认）时不依赖 Boost；`ON` 时才编译 L3。

## 6. 交付

- `include/aead/aead_tls_handshake.h` + `src/modes/aead_tls_handshake.c`（L2）
- `include/aead/aead_tls_stream.hpp`（L3，header-only）
- `src/net/aead_net_{ctx,socket}.{c,h}`（L3.3，可选）
- `tests/api/test_tls_handshake.c`（L2 单元/向量）
- `tests/cxx/test_tls_asio.cpp`（L3 Asio 互操作；Linux epoll）
- `scripts/test-tls-asio.sh`（可重跑门脚本）
- 文档 EN/ZH：`docs/api/aead_tls_handshake.*`、`docs/api/aead_tls_stream.*`、`docs/guide/tls-async.*`

## 7. 子项目

- **SP5a**：L2 握手状态机（纯 C99，传输无关）——字节级对标 OpenSSL/RFC 8448。
- **SP5b**：L3 Asio 流 + L3.3 socket + 互操作测试（EPOLL+ET / IOCP）。
