# `aead_tls_handshake.h` — L2 握手状态机(传输无关)

[English](aead_tls_handshake.en.md) | 简体中文

---

## 函数与常量

`aead_tls_handshake.h` 是 Boost.Asio 集成的 L2 层
(`docs/superpowers/specs/2026-10-24-tls-async-design.md` §3.1)。它是**纯内存、
传输无关**的:输入收到的握手消息,输出自己拥有的待发握手消息,并以事件形式报告
下一步动作。分片、帧化与 socket 属于 L3(`aead::tls::stream`),绝不在此层。

消息顺序与 Transcript-Hash 严格遵循 RFC 8446 §4.4.1 与 RFC 5246 §7.4.9;Finished
构造遵循 RFC 8446 §4.4.3 与 RFC 5246 §7.4.9;密钥调度遵循 RFC 8446 §7.1 与
RFC 5246 §6.3/§8.1。每个构造都与 **RFC 8448** 及 **OpenSSL 3.0.13** 字节级一致。

状态机拥有它能计算的消息(Finished,以及 TLS 1.2 的 ChangeCipherSpec)。调用方拥有
携带扩展的消息(ClientHello、ServerHello、Certificate 等),并通过
`aead_tls_handshake_step()` 输入,使其进入 transcript。

---

## 消息类型

```c
#define AEAD_TLS_HS_MSG_CLIENT_HELLO         1u
#define AEAD_TLS_HS_MSG_SERVER_HELLO         2u
#define AEAD_TLS_HS_MSG_NEW_SESSION_TICKET   4u
#define AEAD_TLS_HS_MSG_END_OF_EARLY_DATA    5u
#define AEAD_TLS_HS_MSG_ENCRYPTED_EXTENSIONS 8u
#define AEAD_TLS_HS_MSG_CERTIFICATE          11u
#define AEAD_TLS_HS_MSG_SERVER_KEY_EXCHANGE  12u
#define AEAD_TLS_HS_MSG_CERTIFICATE_REQUEST  13u
#define AEAD_TLS_HS_MSG_SERVER_HELLO_DONE    14u
#define AEAD_TLS_HS_MSG_CERTIFICATE_VERIFY   15u
#define AEAD_TLS_HS_MSG_CLIENT_KEY_EXCHANGE  16u
#define AEAD_TLS_HS_MSG_FINISHED             20u
#define AEAD_TLS_HS_MSG_KEY_UPDATE           24u
```

`ChangeCipherSpec`(记录内容类型 20)故意缺席:它是记录层消息,绝不进入 transcript。

---

## 事件与状态

```c
typedef enum aead_tls_hs_event {
    AEAD_TLS_HS_WANT_READ = 0,   /* 需从对端读更多字节                    */
    AEAD_TLS_HS_WANT_WRITE,      /* out[] 持有完整待发消息                */
    AEAD_TLS_HS_DONE,            /* 握手完成,进入记录层                   */
    AEAD_TLS_HS_ERROR            /* 协议违规                              */
} aead_tls_hs_event;
```

状态取值(`AEAD_TLS_HS_STATE_*`)见头文件;里程碑
`AEAD_TLS_HS_MILESTONE_EARLY/HANDSHAKE/APPLICATION/COMPLETE` 表示密钥可用的时刻。

---

## 上下文

```c
#define AEAD_TLS_HANDSHAKE_CTX_BYTES 1408u
#define AEAD_TLS_HANDSHAKE_CTX_ALIGN 64u

typedef struct aead_tls_handshake {
    AEAD_ALIGN(AEAD_TLS_HANDSHAKE_CTX_ALIGN)
        uint8_t opaque[AEAD_TLS_HANDSHAKE_CTX_BYTES];
} aead_tls_handshake;
```

1408 字节 = 832 字节头部(magic/version/role/slot/flags/milestones、9 个 64 字节
派生密钥、TLS 1.2 master secret、ECDHE 共享密钥、pre-master secret 与两个
random)+ 64 字节对齐的 512 字节 transcript 摘要上下文。编译期断言保证内部状态
不越界。

---

## `aead_tls_handshake_init`

```c
aead_status aead_tls_handshake_init(aead_tls_handshake *hs,
                                    aead_tls_hs_role role,
                                    uint16_t version,
                                    aead_digest_alg alg,
                                    const aead_tls_suite_info *suite,
                                    const aead_tls_hs_keys *keys);
```

| 项 | 说明 |
| --- | --- |
| 参数 | `role` — 客户端/服务端;`version` — `AEAD_TLS_VERSION_TLS1_2`/`_TLS1_3`;`alg` — 协商哈希;`suite` — 注册表行,可为 `NULL`;`keys` — 密钥材料,可为 `NULL` |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`(role/version/digest 非法) |
| 副作用 | 若提供 PSK,计算 TLS 1.3 early secret |

`aead_tls_hs_keys` 携带密钥调度所需密钥:

```c
typedef struct aead_tls_hs_keys {
    const uint8_t *ecdhe_shared;       size_t ecdhe_shared_len;
    const uint8_t *premaster_secret;   size_t premaster_secret_len;
    const uint8_t *psk;                size_t psk_len;
    const uint8_t *client_random;
    const uint8_t *server_random;
} aead_tls_hs_keys;
```

输入在 init 时**复制**进上下文,调用方可立即释放。

## `aead_tls_handshake_set_keys`

```c
aead_status aead_tls_handshake_set_keys(aead_tls_handshake *hs,
                                        const aead_tls_hs_keys *keys);
```

在 `aead_tls_handshake_init()` 以 `keys == NULL` 调用后，提供（或替换）原始
密钥输入，并（重新）推导 TLS 1.3 early secret。长度限制与 `init()` 相同。
面向「调用方稍后设置密钥」路径：**先不要喂入任何握手消息**。

---

## `aead_tls_handshake_step`

```c
aead_tls_hs_event aead_tls_handshake_step(aead_tls_handshake *hs,
                                          const uint8_t *in, size_t in_len,
                                          uint8_t *out, size_t out_cap,
                                          size_t *out_len);
```

| 项 | 说明 |
| --- | --- |
| `in`/`in_len` | 零到多条**完整**握手消息(4 字节头 + body),本端发送或对端收到;`NULL`/0 表示"产生下一条出站消息" |
| `out`/`out_cap` | 当返回 `AEAD_TLS_HS_WANT_WRITE` 时接收完整出站握手消息 |
| 返回 | `AEAD_TLS_HS_WANT_READ`、`_WANT_WRITE`、`_DONE`、`_ERROR` |

每条消息(含头部)进入 Transcript-Hash,推进消息顺序状态机,并在每个里程碑运行
密钥调度。乱序消息返回 `_ERROR`;可选消息(未请求客户端认证时的 Certificate、
静态 RSA 的 ServerKeyExchange、CertificateRequest、EndOfEarlyData、握手后
NewSessionTicket/KeyUpdate)可跳过。

---

## Finished / transcript / 密钥

```c
aead_status aead_tls_handshake_finished(aead_tls_handshake *hs, int is_client,
                                        uint8_t *out, size_t out_len);
aead_status aead_tls_handshake_verify_finished(aead_tls_handshake *hs,
                                               int is_client,
                                               const uint8_t *verify_data,
                                               size_t verify_len);
aead_status aead_tls_handshake_transcript_hash(aead_tls_handshake *hs,
                                               uint8_t *out, size_t out_cap,
                                               size_t *out_len);
aead_status aead_tls_handshake_secret(const aead_tls_handshake *hs,
                                      unsigned milestone,
                                      uint8_t *out, size_t out_cap,
                                      size_t *out_len);
aead_status aead_tls_handshake_change_cipher_spec(aead_tls_handshake *hs);
aead_status aead_tls_handshake_alert(aead_tls_handshake *hs, uint8_t level,
                                     uint8_t description);
```

| 函数 | 说明 |
| --- | --- |
| `aead_tls_handshake_finished` | 计算 verify_data(TLS 1.2 为 12 字节,TLS 1.3 为 HashLen);transcript **不得**已包含该 Finished |
| `aead_tls_handshake_verify_finished` | 常数时间比较收到的 verify_data |
| `aead_tls_handshake_transcript_hash` | 当前 Transcript-Hash |
| `aead_tls_handshake_secret` | 复制派生密钥(`AEAD_TLS_HS_MILESTONE_*`) |
| `aead_tls_handshake_change_cipher_spec` | 记录 CCS;绝不进入 transcript |
| `aead_tls_handshake_alert` | 致命告警(level 2)使握手失败;警告(level 1)关闭,除非已完成 |

```c
aead_tls_hs_state   aead_tls_handshake_state(const aead_tls_handshake *hs);
aead_tls_hs_role    aead_tls_handshake_role(const aead_tls_handshake *hs);
uint16_t            aead_tls_handshake_version(const aead_tls_handshake *hs);
unsigned            aead_tls_handshake_milestones(const aead_tls_handshake *hs);
void                aead_tls_handshake_clear(aead_tls_handshake *hs);
```

---

## 参见

- [`aead_kdf.h`](aead_kdf.zh.md) — PRF、密钥调度、Finished、exporter
- [`aead_tls.h`](aead_tls.zh.md) — 套件注册表与记录层
