# `aead_poly1305.h` — Poly1305 一次性认证器

[English](aead_poly1305.en.md) | 简体中文

---

## 函数与常量

Poly1305 是**一次性** MAC：一个密钥绝不能认证两条消息。API 在结构上强制这
一点：密钥在 init 时必需，`final` 终结上下文，之后任何 `update` 都返回
`AEAD_ERR_STATE`。不重新显式 init 就无法认证第二条消息。

| 宏 | 值 |
| --- | --- |
| `AEAD_POLY1305_KEY_SIZE` | 32 |
| `AEAD_POLY1305_TAG_SIZE` | 16 |
| `AEAD_POLY1305_CTX_BYTES` | 192 |
| `AEAD_POLY1305_CTX_ALIGN` | 64 |

**上下文布局（192 字节，64 对齐）**：头部 16 | `r`（基数 2^26，5 个 limb）20
补齐到 24 | `h`（基数 2^26，5 个 limb）20 补齐到 24 | `pad s`（4 × u32）16 |
AVX2 `r`（44/44/42）24 | AVX2 `h`（44/44/42）24 | 部分块缓冲区 16 | 缓冲长度 4 |
finalised 标志 4 | 填充 44。

**可移植的基数 2^26 与 AVX2 的 44/44/42 两种表示同时驻留**，所以上下文可以
交给任一后端而无需转换步骤。这花 48 字节，消除了一整类"一条路径转换了、另一条
忘了"的缺陷。

---

## `aead_poly1305_init`

```c
aead_status aead_poly1305_init(aead_poly1305_ctx *ctx,
                               const uint8_t key[AEAD_POLY1305_KEY_SIZE]);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `ctx` — 调用方存储；`key` — 32 字节一次性密钥（`r` 被 clamp，`s` 保留） |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_CTX_CORRUPT`（若 ctx 之前被用作其他 kind） |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

---

## `aead_poly1305_update`

```c
aead_status aead_poly1305_update(aead_poly1305_ctx *ctx,
                                 const uint8_t *data, size_t len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `data` — 输入；`len` — 任意字节数，含 0 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_STATE`（`final` 之后）、`AEAD_ERR_CTX_CORRUPT` |
| 调用次数 | `final()` 之前任意多次 |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

---

## `aead_poly1305_final`

```c
aead_status aead_poly1305_final(aead_poly1305_ctx *ctx,
                                uint8_t tag[AEAD_POLY1305_TAG_SIZE]);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `ctx` — 上下文；`tag` — 16 字节输出 |
| 返回 | `AEAD_OK`。写入 16 字节标签并终结 |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_STATE`（已 final 过）、`AEAD_ERR_CTX_CORRUPT` |
| **不清零** | **上下文在 `final` 之后不清零**，所以调用方可以先比较标签再调用 `clear()`。这是有意的：清零发生在 `final` 会让"先 final 再比较"的常见模式失效 |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

---

## `aead_poly1305`（一次性）

```c
aead_status aead_poly1305(const uint8_t key[AEAD_POLY1305_KEY_SIZE],
                          const uint8_t *data, size_t len,
                          uint8_t tag[AEAD_POLY1305_TAG_SIZE]);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `key` — 32 字节一次性密钥；`data` — 输入，`len == 0` 时可为 NULL；`tag` — 16 字节输出 |
| 返回 | `AEAD_OK`。`tag = Poly1305(key, data, len)` |
| 错误码 | `AEAD_ERR_NULL_PTR` |
| 线程安全 | 是（无状态） |
| 常数时间 | 是 |

---

## `aead_poly1305_verify`

```c
aead_status aead_poly1305_verify(const uint8_t key[AEAD_POLY1305_KEY_SIZE],
                                 const uint8_t *data, size_t len,
                                 const uint8_t tag[AEAD_POLY1305_TAG_SIZE]);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | 同上，`tag` 是待验证的标签 |
| 返回 | 标签匹配时 `AEAD_OK` |
| 错误码 | `AEAD_ERR_AUTH_FAILED`（不匹配）、`AEAD_ERR_NULL_PTR` |
| 线程安全 | 是 |
| 常数时间 | **是**。比较是常数时间的（`aead_ct_memcmp`） |

---

## `aead_poly1305_clear`

```c
void aead_poly1305_clear(aead_poly1305_ctx *ctx);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `ctx` — NULL 安全 |
| 返回 | 无 |
| 错误码 | 无 |
| 幂等性 | 对 NULL 安全、两次安全 |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

---

## 一次性密钥规则

Poly1305 的安全性完全依赖"一个密钥只认证一条消息"。用同一密钥认证两条消息会
泄露足够的信息来伪造任意消息的标签。

本 API 通过结构强制这一点（`final` 之后 `update` 返回 `AEAD_ERR_STATE`），
但**不阻止**你用同一个密钥字节重新 init 一个上下文。那仍然是调用方的错误，
库无法检测。

在 ChaCha20-Poly1305 中，Poly1305 密钥由 ChaCha20 密钥流的前 32 字节派生，
每条消息的 nonce 不同，所以密钥自然唯一。直接用本 API 时，密钥必须来自一个
CSPRNG 或一个 KDF，并且每条消息重新生成。

---

## 另见

- [`aead_chacha20.h`](aead_chacha20.zh.md) — ChaCha20 密钥流（Poly1305 密钥的来源）
- [`aead_aead.h`](aead_aead.zh.md) — 融合的 ChaCha20-Poly1305
- [guide/security.zh.md](../guide/security.zh.md) — 一次性密钥规则
