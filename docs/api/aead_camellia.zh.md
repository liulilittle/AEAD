# `aead_camellia.h` — Camellia 分组密码（RFC 3713）

[English](aead_camellia.en.md) | 简体中文

---

## 函数与常量

Camellia，支持 128/192/256 位密钥、16 字节分组。由 NTT 与三菱设计，RFC 3713
标准化；出现在 TLS 套件 `0x0041/0x0042/0x0084/0x0085`（CBC）与
`0xC072`-`0xC077`（GCM）。密钥表存放于 `aead_camellia_key`，与 `aead_key` 独立。

| 宏 | 值 |
| --- | --- |
| `AEAD_CAMELLIA_BLOCK_SIZE` | 16 |
| `AEAD_CAMELLIA_KEY_SIZE_128` | 16 |
| `AEAD_CAMELLIA_KEY_SIZE_192` | 24 |
| `AEAD_CAMELLIA_KEY_SIZE_256` | 32 |
| `AEAD_CAMELLIA_ROUNDS_128` | 18 |
| `AEAD_CAMELLIA_ROUNDS_256` | 24 |
| `AEAD_CAMELLIA_RK_BYTES` | 272 |

---

## `aead_camellia_init`

```c
aead_status aead_camellia_init(aead_camellia_key *ctx,
                               const uint8_t *key, size_t key_len);
```

| 项 | 说明 |
| --- | --- |
| 参数 | `key_len` 必须为 16、24 或 32 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_KEY_LEN` |
| 失败时 | `ctx` 被完全清零 |
| 线程安全 | 是 |

---

## `aead_camellia_clear`

```c
void aead_camellia_clear(aead_camellia_key *ctx);
```

清零上下文。对 `NULL` 安全、重复调用安全。

---

## `aead_camellia_encrypt_block` / `aead_camellia_decrypt_block`

```c
aead_status aead_camellia_encrypt_block(const aead_camellia_key *ctx,
                                        const uint8_t *in, uint8_t *out);
aead_status aead_camellia_decrypt_block(const aead_camellia_key *ctx,
                                        const uint8_t *in, uint8_t *out);
```

| 项 | 说明 |
| --- | --- |
| 参数 | `in`/`out` — 各 16 字节 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_OVERLAP`、`AEAD_ERR_STATE` |
| 原地 | 支持 `in == out`；部分重叠为 `AEAD_ERR_OVERLAP` |
| 失败时 | `out` 不被改动 |
| 线程安全 | 是 |
| 常数时间 | **否**——查表 S 盒（见下） |

### 常数时间警告

便携实现使用由秘密数据索引的查表，对缓存时序攻击者**不是常数时间**。x86-64 与
AArch64 均无 Camellia 指令。仅在威胁模型不含缓存时序时使用 Camellia。

---

## `aead_camellia_encrypt_blocks` / `aead_camellia_decrypt_blocks`

```c
aead_status aead_camellia_encrypt_blocks(const aead_camellia_key *ctx,
                                         const uint8_t *in, uint8_t *out, size_t nblocks);
aead_status aead_camellia_decrypt_blocks(const aead_camellia_key *ctx,
                                         const uint8_t *in, uint8_t *out, size_t nblocks);
```

| 项 | 说明 |
| --- | --- |
| 返回 | `AEAD_OK` |
| 错误 | 分组调用错误，以及 `nblocks * 16` 溢出 `size_t` 时的 `AEAD_ERR_LENGTH_LIMIT` |
| `nblocks == 0` | 成功空操作，仍会校验上下文 |
| 原地 | 支持；部分重叠在首次写入前拒绝 |

实测比 OpenSSL 的 Camellia 慢 3.8-3.9 倍；见 `docs/performance.md` §9。

---

## `aead_camellia_ecb_encrypt` / `aead_camellia_ecb_decrypt`

```c
aead_status aead_camellia_ecb_encrypt(const aead_camellia_key *ctx,
                                      const uint8_t *in, size_t len,
                                      uint8_t *out, size_t out_cap);
aead_status aead_camellia_ecb_decrypt(const aead_camellia_key *ctx,
                                      const uint8_t *in, size_t len,
                                      uint8_t *out, size_t out_cap);
```

| 项 | 说明 |
| --- | --- |
| 参数 | `len` — 非零 16 的倍数 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_INVALID_ARG`（`len == 0`）、`AEAD_ERR_INCOMPLETE_BLOCK`（`len % 16 != 0`）、`AEAD_ERR_BUFFER_TOO_SMALL`（`out_cap < len`） |

ECB 是确定性的且泄露分组相等性。仅为 KAT 合规与遗留互操作，绝不用于新的机密数据。
