# `aead_chacha20.h` — ChaCha20 与 XChaCha20（RFC 8439）

[English](aead_chacha20.en.md) | 简体中文

---

## 函数与常量

一个上下文支持三种 nonce 形式：

| nonce 长度 | 布局 | 计数器宽度 |
| --- | --- | --- |
| 8 字节 | 原始 DJB 布局：64 位计数器 + 64 位 nonce | 64 位 |
| 12 字节 | IETF 布局：32 位计数器 + 96 位 nonce | 32 位 |
| 24 字节 | XChaCha20：用前 16 字节经 HChaCha20 派生 subkey，再用剩余 8 字节作 IETF 布局（前面补四个零字节） | 32 位 |

**耗尽总是被报告，从不回绕。**

| 宏 | 值 |
| --- | --- |
| `AEAD_CHACHA20_KEY_SIZE` | 32 |
| `AEAD_CHACHA20_BLOCK_SIZE` | 64 |
| `AEAD_CHACHA20_NONCE_IETF` | 12 |
| `AEAD_CHACHA20_NONCE_DJB` | 8 |
| `AEAD_CHACHA20_NONCE_X` | 24 |
| `AEAD_CHACHA20_CTX_BYTES` | 192 |
| `AEAD_CHACHA20_CTX_ALIGN` | 64 |

**上下文布局（192 字节，64 对齐）**：头部 16 | `state[16] u32` 64 | 密钥流块 64 |
HChaCha20 subkey 32 | 块位置 4 | flags 4 | 填充 8。

---

## `aead_chacha20_init`

```c
aead_status aead_chacha20_init(aead_chacha20_ctx *ctx,
                               const uint8_t *key,
                               const uint8_t *nonce, size_t nonce_len,
                               uint64_t counter);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `ctx` — 调用方存储，≥ 192 字节，64 对齐，内容被忽略；`key` — 32 字节，必需；`nonce` — 8、12 或 24 字节；`counter` — 初始块计数器，必须适合该 nonce 形式的计数器宽度 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_NONCE_LEN`、`AEAD_ERR_COUNTER_EXHAUSTED`（计数器超出该形式的范围）、`AEAD_ERR_NOT_SUPPORTED`、`AEAD_ERR_BACKEND_UNAVAILABLE` |
| `nonce == NULL` | 仅当 `nonce_len == 0`，而这是被拒绝的：每种 ChaCha20 布局都需要 nonce |
| 失败时 | 上下文被清零 |
| 密钥保留 | 上下文**不保留** key/nonce 的副本（它们被展开进状态） |
| 线程安全 | 每对象安全；不同对象跨线程安全 |
| 常数时间 | 是 |

---

## `aead_chacha20_keystream`

```c
aead_status aead_chacha20_keystream(aead_chacha20_ctx *ctx,
                                    uint8_t *out, size_t len,
                                    size_t out_cap);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `out` — 输出缓冲区；`len` — 字节数；`out_cap` — 必须 ≥ `len` |
| 返回 | `AEAD_OK`。输出**原始密钥流**（未 XOR） |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_STATE`、`AEAD_ERR_COUNTER_EXHAUSTED` |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

**警告**：原始密钥流是密钥材料。把密钥流直接暴露给攻击者等同于泄露密钥。
只有在实现另一个密码构造（例如自己实现 AEAD）时才需要它。

---

## `aead_chacha20_update`

```c
aead_status aead_chacha20_update(aead_chacha20_ctx *ctx,
                                 const uint8_t *in, size_t len,
                                 uint8_t *out, size_t out_cap);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `in` — 输入；`len` — 任意分片长度，含 0；`out` — 输出；`out_cap` — 必须 ≥ `len` |
| 返回 | `AEAD_OK`。执行 `out = in XOR keystream` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_OVERLAP`、`AEAD_ERR_STATE`、`AEAD_ERR_COUNTER_EXHAUSTED` |
| 就地 | `in == out` 支持；部分重叠是 `AEAD_ERR_OVERLAP` |
| 失败时 | `out` 不被触碰 |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

**性能说明（当前状态）**：本函数走**纯软件路径，约 5.7 cpb**。融合的
`aead_chacha20_poly1305_seal()` 是约 0.49 cpb。差距约 12 倍，原因是两条不同的
代码路径：融合路径有专门的 AVX2/AVX-512 内核，而本函数目前调用便携实现。
**这个缺口正在修复中。** 在修复之前，如果性能重要且不需要独立密钥流，请用
融合的 AEAD API。

---

## `aead_chacha20_remaining` / `aead_chacha20_consumed`

```c
uint64_t aead_chacha20_remaining(const aead_chacha20_ctx *ctx);
uint64_t aead_chacha20_consumed(const aead_chacha20_ctx *ctx);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | `remaining`：计数器域耗尽前还剩的字节数；`consumed`：已消耗的字节数 |
| 返回类型 | `uint64_t`，**不是 `size_t`**，所以在 32 位平台上不会饱和 |
| 错误码 | 无。无效上下文返回 0 |
| 线程安全 | 是（只读） |
| 常数时间 | 是 |

---

## `aead_chacha20_clear`

```c
void aead_chacha20_clear(aead_chacha20_ctx *ctx);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `ctx` — NULL 安全 |
| 返回 | 无 |
| 错误码 | 无 |
| 幂等性 | 对 NULL 安全、两次安全、对全零块安全 |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

清除密钥状态与缓冲的密钥流。

---

## `aead_hchacha20`

```c
aead_status aead_hchacha20(const uint8_t *key, const uint8_t *nonce16,
                           uint8_t *subkey);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `key` — 32 字节；`nonce16` — 16 字节；`subkey` — 32 字节输出 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_OVERLAP`（`subkey` 与 `key` 或 `nonce16` 重叠） |
| 线程安全 | 是（无状态） |
| 常数时间 | 是 |

RFC 8439 第 2.3 节的 HChaCha20：从 32 字节密钥与 16 字节 nonce 派生 32 字节
subkey。独立提供，使 XChaCha20-Poly1305 无需流式上下文即可构建。`subkey`
**不得**与 `key` 或 `nonce16` 重叠。

---

## 另见

- [`aead_aead.h`](aead_aead.zh.md) — ChaCha20-Poly1305 / XChaCha20-Poly1305（融合路径）
- [`aead_poly1305.h`](aead_poly1305.zh.md) — Poly1305 一次性认证器
- [performance.md](../performance.md) — 两条路径的实测差距
