# `aead_kdf.h` — SHA-256、HMAC-SHA256、HKDF-SHA256、CMAC-AES

[English](aead_kdf.en.md) | 简体中文

---

## 概述

包含 SHA-256 是因为没有它就没有 HKDF-SHA256，也因为每个需要派生密钥的 AEAD
使用方都至少需要一个摘要。暴露它正是让本库保持零依赖的原因：否则一个需要
哈希的调用方会去链接第二个密码库。

---

## SHA-256（FIPS 180-4）

```c
#define AEAD_SHA256_CTX_BYTES       192u
#define AEAD_SHA256_CTX_ALIGN       64u

typedef struct aead_sha256_ctx {
    AEAD_ALIGN(AEAD_SHA256_CTX_ALIGN) uint8_t opaque[AEAD_SHA256_CTX_BYTES];
} aead_sha256_ctx;
```

**上下文布局（192 字节，64 对齐）**：头部 16 | 状态 32 | 位计数器 8 | 缓冲区
128 | 填充 8。

128 字节缓冲区是分组大小的两倍，因为 SHA-NI 路径每次迭代处理两个分组，需要
两者同时驻留。

### `aead_sha256_init`

```c
aead_status aead_sha256_init(aead_sha256_ctx *ctx);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `ctx` — 调用方存储 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR` |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_sha256_update`

```c
aead_status aead_sha256_update(aead_sha256_ctx *ctx,
                               const uint8_t *data, size_t len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `data` — 任意长度，含 0 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_STATE`（已 final） |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_sha256_final`

```c
aead_status aead_sha256_final(aead_sha256_ctx *ctx,
                              uint8_t out[AEAD_SHA256_DIGEST_BYTES]);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `out` — 32 字节输出 |
| 返回 | `AEAD_OK`。**上下文之后保持已终结** |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_STATE` |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_sha256_clear`

```c
void aead_sha256_clear(aead_sha256_ctx *ctx);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | NULL 安全 |
| 返回 | 无 |
| 错误码 | 无 |
| 幂等性 | 对 NULL 安全、两次安全 |
| 常数时间 | 是 |

### `aead_sha256`（一次性）

```c
aead_status aead_sha256(const uint8_t *data, size_t len,
                        uint8_t out[AEAD_SHA256_DIGEST_BYTES]);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `data` — `len == 0` 时可为 NULL |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR` |
| 线程安全 | 是（无状态） |
| 常数时间 | 是 |

**性能**：SHA-256 约 1.07 cpb，与 OpenSSL 持平（1.00x）。

---

## HMAC-SHA256（RFC 2104）

```c
#define AEAD_HMAC_SHA256_CTX_BYTES  448u
#define AEAD_HMAC_SHA256_CTX_ALIGN  64u
```

**上下文布局（448 字节，64 对齐）**：头部 16 | 内层 SHA-256 192 | 外层
SHA-256 192 | 填充 48。

需要两个完整 SHA-256 状态：外层哈希在知道内层摘要之前无法开始，而增量 API
无法重新计算内层。外层状态在 init 时已用 opad 预置，所以不需要单独的密钥块。

### `aead_hmac_sha256_init`

```c
aead_status aead_hmac_sha256_init(aead_hmac_sha256_ctx *ctx,
                                  const uint8_t *key, size_t key_len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `key` — 任意长度；超过 64 字节的密钥先被哈希（RFC 2104） |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR` |
| 线程安全 | 每对象安全 |
| 常数时间 | 密钥处理耗时只依赖 `key_len` |

### `aead_hmac_sha256_update`

```c
aead_status aead_hmac_sha256_update(aead_hmac_sha256_ctx *ctx,
                                    const uint8_t *data, size_t len);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_STATE` |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_hmac_sha256_final`

```c
aead_status aead_hmac_sha256_final(aead_hmac_sha256_ctx *ctx,
                                   uint8_t out[AEAD_SHA256_DIGEST_BYTES]);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `out` — 32 字节输出 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_STATE` |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_hmac_sha256_clear`

```c
void aead_hmac_sha256_clear(aead_hmac_sha256_ctx *ctx);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | NULL 安全 |
| 返回 | 无 |
| 错误码 | 无 |
| 幂等性 | 对 NULL 安全、两次安全 |
| 常数时间 | 是 |

### `aead_hmac_sha256`（一次性）

```c
aead_status aead_hmac_sha256(const uint8_t *key, size_t key_len,
                             const uint8_t *data, size_t len,
                             uint8_t out[AEAD_SHA256_DIGEST_BYTES]);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR` |
| 线程安全 | 是 |
| 常数时间 | 是 |

### `aead_hmac_sha256_verify`

```c
aead_status aead_hmac_sha256_verify(const uint8_t *key, size_t key_len,
                                    const uint8_t *data, size_t len,
                                    const uint8_t mac[AEAD_SHA256_DIGEST_BYTES]);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | 匹配时 `AEAD_OK` |
| 错误码 | `AEAD_ERR_AUTH_FAILED`（不匹配）、`AEAD_ERR_NULL_PTR` |
| 线程安全 | 是 |
| 常数时间 | **是**（常数时间比较） |

---

## 通用 HMAC（任意摘要）

`aead_hmac_*` 家族是上述 HMAC-SHA256 函数的**摘要参数化形式**：同一构造，
摘要换为任意具有 HMAC 定义的 `aead_digest_alg`。SHA-256 特化版是它的薄封装。

### 上下文

```c
#define AEAD_HMAC_CTX_BYTES   1088u
#define AEAD_HMAC_CTX_ALIGN   64u

typedef struct aead_hmac_ctx {
    AEAD_ALIGN(AEAD_HMAC_CTX_ALIGN)
        uint8_t opaque[AEAD_HMAC_CTX_BYTES];
} aead_hmac_ctx;
```

### `aead_hmac_ctx_bytes`

```c
size_t aead_hmac_ctx_bytes(aead_digest_alg alg);
```

算法实际需要的 `ctx` 字节数；若 `alg` 无 HMAC 构造则为 0。
恒 `<= AEAD_HMAC_CTX_BYTES`。

### `aead_hmac_init` / `aead_hmac_update` / `aead_hmac_final` / `aead_hmac_clear`

```c
aead_status aead_hmac_init(aead_hmac_ctx *ctx, aead_digest_alg alg,
                           const uint8_t *key, size_t key_len);
aead_status aead_hmac_update(aead_hmac_ctx *ctx,
                             const uint8_t *data, size_t len);
aead_status aead_hmac_final(aead_hmac_ctx *ctx, uint8_t *mac,
                            size_t mac_cap, size_t *mac_len);
void aead_hmac_clear(aead_hmac_ctx *ctx);
```

| 项 | 说明 |
| --- | --- |
| 密钥 | 任意长度；超过摘要块长的密钥先哈希（RFC 2104） |
| `key` | 当 `key_len == 0` 时可为 NULL |
| `mac_cap` | 至少为摘要长度 |
| `mac_len` | 可选；接收写入字节数 |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`、`AEAD_ERR_STATE` |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_hmac`（一次性）

```c
aead_status aead_hmac(aead_digest_alg alg, const uint8_t *key,
                      size_t key_len, const uint8_t *data, size_t len,
                      uint8_t *mac, size_t mac_cap, size_t *mac_len);
```

对 `data` 的 HMAC 一次性计算。参数与错误码同流式形态。

---

## 通用 HKDF（任意摘要）

`aead_hkdf_*` 家族是上述 HKDF-SHA256 函数的**摘要参数化形式**（RFC 5869）。

### 上限

```c
#define AEAD_HKDF_MAX_OUT_BYTES   (255u * 64u)   /* 16320 */
```

`okm_len` 超过 `255 * HashLen` 为 `AEAD_ERR_LENGTH_LIMIT`：单字节计数器会回绕。

### `aead_hkdf_extract`

```c
aead_status aead_hkdf_extract(aead_digest_alg alg,
                              const uint8_t *salt, size_t salt_len,
                              const uint8_t *ikm, size_t ikm_len,
                              uint8_t *prk, size_t prk_cap,
                              size_t *prk_len);
```

PRK = HMAC-Hash(salt, IKM)。salt 缺失（NULL 或 `salt_len == 0`）为
RFC 5869 的 HashLen 个零字节，与空密钥等价。`prk_cap` 至少为摘要长度；
`prk_len` 接收摘要长度。

### `aead_hkdf_expand`

```c
aead_status aead_hkdf_expand(aead_digest_alg alg,
                             const uint8_t *prk, size_t prk_len,
                             const uint8_t *info, size_t info_len,
                             uint8_t *okm, size_t okm_len);
```

OKM = T(1) || T(2) || ... 截断到 `okm_len`，其中
T(i) = HMAC-Hash(PRK, T(i-1) || info || i)。

### `aead_hkdf`（一次性 extract + expand）

```c
aead_status aead_hkdf(aead_digest_alg alg,
                      const uint8_t *salt, size_t salt_len,
                      const uint8_t *ikm, size_t ikm_len,
                      const uint8_t *info, size_t info_len,
                      uint8_t *okm, size_t okm_len);
```

先 extract 后 expand；返回前 PRK 已清零。

---

## HKDF-SHA256（RFC 5869）

```c
#define AEAD_HKDF_SHA256_CTX_BYTES  576u
#define AEAD_HKDF_SHA256_CTX_ALIGN  64u
#define AEAD_HKDF_SHA256_PRK_BYTES  32u
#define AEAD_HKDF_SHA256_MAX_OUT    (255u * 32u)   /* 8160 */
```

**上下文布局（576 字节，64 对齐）**：头部 16 | HMAC 上下文 384 | T(n-1) 块 32
| 填充 144。

### `aead_hkdf_sha256_extract`

```c
aead_status aead_hkdf_sha256_extract(const uint8_t *salt, size_t salt_len,
                                     const uint8_t *ikm, size_t ikm_len,
                                     uint8_t prk[AEAD_HKDF_SHA256_PRK_BYTES]);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `salt` — `salt_len == 0` 时可为 NULL，RFC 5869 2.2 定义为 32 个零字节；`ikm` — `ikm_len == 0` 时可为 NULL |
| 返回 | `AEAD_OK`。`PRK = HMAC-SHA256(salt, IKM)` |
| 错误码 | `AEAD_ERR_NULL_PTR`（`len` 非零而指针为 NULL） |
| 线程安全 | 是（无状态） |
| 常数时间 | 是 |

### `aead_hkdf_sha256_expand`

```c
aead_status aead_hkdf_sha256_expand(const uint8_t prk[AEAD_HKDF_SHA256_PRK_BYTES],
                                    const uint8_t *info, size_t info_len,
                                    uint8_t *out, size_t out_len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `prk` — 32 字节伪随机密钥；`info` — 上下文信息，可为 NULL 且长度为 0；`out` — 输出；`out_len` — 字节数 |
| 返回 | `AEAD_OK`。`OKM = T(1) || T(2) || ... 截断到 out_len` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_LENGTH_LIMIT`（`out_len > 8160`，T(i) 计数器会在 256 处回绕并静默重复 OKM） |
| 线程安全 | 是（无状态） |
| 常数时间 | 是 |

### `aead_hkdf_sha256_expand_init` / `_update` / `_clear`（流式展开）

```c
aead_status aead_hkdf_sha256_expand_init(aead_hkdf_sha256_ctx *ctx,
                                         const uint8_t prk[AEAD_HKDF_SHA256_PRK_BYTES],
                                         const uint8_t *info,
                                         size_t info_len);
aead_status aead_hkdf_sha256_expand_update(aead_hkdf_sha256_ctx *ctx,
                                           uint8_t *out, size_t len);
void aead_hkdf_sha256_expand_clear(aead_hkdf_sha256_ctx *ctx);
```

| 项目 | 说明 |
| --- | --- |
| 用途 | 让调用方增量消费输出。持有运行的 T(n-1)，所以各次调用的长度之和可以 ≤ 8160 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_STATE`、`AEAD_ERR_LENGTH_LIMIT`（累计超过 8160） |
| 输出一致性 | **与一次性形式产生字节完全相同的结果** |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_hkdf_sha256`（一次性提取+展开）

```c
aead_status aead_hkdf_sha256(const uint8_t *salt, size_t salt_len,
                             const uint8_t *ikm, size_t ikm_len,
                             const uint8_t *info, size_t info_len,
                             uint8_t *out, size_t out_len);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | `AEAD_OK`。先提取再展开；**PRK 在返回前被清零** |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_LENGTH_LIMIT` |
| 线程安全 | 是 |
| 常数时间 | 是 |

---

## TLS 1.2 密钥调度、Finished 与 exporter（RFC 5246、RFC 5705）

```c
#define AEAD_TLS12_RANDOM_BYTES          32u
#define AEAD_TLS12_MASTER_SECRET_BYTES   48u
#define AEAD_TLS12_VERIFY_DATA_BYTES     12u

aead_status aead_tls12_master_secret(aead_digest_alg alg,
    const uint8_t *premaster_secret, size_t premaster_secret_len,
    const uint8_t client_random[32], const uint8_t server_random[32],
    uint8_t out[48]);
aead_status aead_tls12_key_block(aead_digest_alg alg,
    const uint8_t master_secret[48],
    const uint8_t client_random[32], const uint8_t server_random[32],
    uint8_t *out, size_t out_len);
aead_status aead_tls12_finished(aead_digest_alg alg,
    const uint8_t master_secret[48], int is_client,
    const uint8_t *handshake_hash, size_t handshake_hash_len,
    uint8_t out[12]);
aead_status aead_tls12_exporter(aead_digest_alg alg,
    const uint8_t master_secret[48],
    const uint8_t *label, size_t label_len,
    const uint8_t client_random[32], const uint8_t server_random[32],
    const uint8_t *context, size_t context_len,
    int use_context, uint8_t *out, size_t out_len);
```

| 函数 | 构造 |
| --- | --- |
| `aead_tls12_master_secret` | `PRF(pre_master_secret, "master secret", client_random \|\| server_random)[0..47]`（RFC 5246 §8.1） |
| `aead_tls12_key_block` | `PRF(master_secret, "key expansion", server_random \|\| client_random)`（RFC 5246 §6.3） |
| `aead_tls12_finished` | `PRF(master_secret, "client finished"/"server finished", Hash(handshake_messages))[0..11]`（RFC 5246 §7.4.9） |
| `aead_tls12_exporter` | `PRF(master_secret, label, client_random \|\| server_random \|\| context_value_length \|\| context_value)`（RFC 5705 §4） |

`use_context` 对应 OpenSSL 的 `SSL_export_keying_material(..., use_context)`:
为 0 时省略 context;为 1 时即使 context 为空也追加**2 字节大端 context 长度**。
两种情形不可互换。

## TLS 1.3 Finished 与 exporter（RFC 8446）

```c
aead_status aead_tls13_finished_key(aead_digest_alg alg,
    const uint8_t *base_secret, size_t base_secret_len,
    uint8_t *out, size_t out_len);
aead_status aead_tls13_finished(aead_digest_alg alg,
    const uint8_t *finished_key, size_t finished_key_len,
    const uint8_t *transcript_hash, size_t transcript_hash_len,
    uint8_t *out, size_t out_len);
aead_status aead_tls13_exporter(aead_digest_alg alg,
    const uint8_t *exporter_secret, size_t exporter_secret_len,
    const char *label, const uint8_t *context, size_t context_len,
    uint8_t *out, size_t out_len);
```

| 函数 | 构造 |
| --- | --- |
| `aead_tls13_finished_key` | `finished_key = HKDF-Expand-Label(BaseKey, "finished", "", HashLen)`（RFC 8446 §4.4.3） |
| `aead_tls13_finished` | `HMAC(finished_key, Transcript-Hash(...))`（RFC 8446 §4.4.3） |
| `aead_tls13_exporter` | `HKDF-Expand-Label(Derive-Secret(Secret, label, ""), "exporter", Hash(context_value), key_length)`（RFC 8446 §7.5） |

TLS 1.3 exporter 是**两步**构造（RFC 8446 §7.5）；无 context 与空 context 结果相同。

---

## 另见

- [`aead_tls_handshake.h`](aead_tls_handshake.zh.md) — L2 握手状态机
- [`aead_digest.h`](aead_digest.zh.md) — 16 种摘要与 XOF
- [guide/digests.zh.md](../guide/digests.zh.md) — 摘要库用法
