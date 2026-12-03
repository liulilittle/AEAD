# `aead_aria.h` — ARIA 分组密码（RFC 5794）

[English](aead_aria.en.md) | 简体中文

---

## 函数与常量

ARIA（Academy, Research Institute, Agency）是韩国 128 位分组密码，支持
128/192/256 位密钥，RFC 5794 标准化。出现在 TLS 套件 `0xC03C`-`0xC03F`（CBC）
与 `0xC050`-`0xC057`（GCM）。密钥表存放于 `aead_aria_key`，与 `aead_key` 独立。

| 宏 | 值 |
| --- | --- |
| `AEAD_ARIA_BLOCK_SIZE` | 16 |
| `AEAD_ARIA_KEY_SIZE_128` / `_192` / `_256` | 16 / 24 / 32 |
| `AEAD_ARIA_MIN_KEY_SIZE` / `MAX_KEY_SIZE` | 16 / 32 |
| `AEAD_ARIA_MAX_ROUNDS` | 16 |
| `AEAD_ARIA_MAX_ROUND_KEYS` | 17 |
| `AEAD_ARIA_RK_BYTES` | 17 × 16 = 272 |
| `AEAD_ARIA_KEY_ALIGN` | 16 |
| `AEAD_ARIA_KEY_BYTES` | 560（完整上下文，含对齐） |

---

## `aead_aria_init`

```c
aead_status aead_aria_init(aead_aria_key *key,
                           const uint8_t *key_bytes, size_t key_len);
```

| 项 | 说明 |
| --- | --- |
| 参数 | `key_len` 必须为 16、24 或 32 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_KEY_LEN` |
| 失败时 | 上下文被完全清零 |
| 线程安全 | 是 |

---

## `aead_aria_clear`

```c
void aead_aria_clear(aead_aria_key *key);
```

清零上下文。对 `NULL` 安全、重复调用安全。

---

## `aead_aria_encrypt_block` / `aead_aria_decrypt_block`

```c
aead_status aead_aria_encrypt_block(const aead_aria_key *key,
                                    const uint8_t *in, uint8_t *out);
aead_status aead_aria_decrypt_block(const aead_aria_key *key,
                                    const uint8_t *in, uint8_t *out);
```

| 项 | 说明 |
| --- | --- |
| 参数 | `in`/`out` — 各 16 字节 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_OVERLAP`、`AEAD_ERR_STATE`、`AEAD_ERR_CTX_CORRUPT` |
| 原地 | 支持 `in == out`；部分重叠为 `AEAD_ERR_OVERLAP` |
| 失败时 | `out` 不被改动 |
| 线程安全 | 是 |
| 常数时间 | **否**——S 盒由秘密数据索引 |

### 常数时间警告

ARIA 的替换层使用由秘密数据索引的 S 盒，便携路径**不是常数时间**。x86-64 与
AArch64 均无 ARIA 指令。禁止在攻击者可观测缓存时序的场景使用 ARIA。

---

## `aead_aria_encrypt_blocks` / `aead_aria_decrypt_blocks`

```c
aead_status aead_aria_encrypt_blocks(const aead_aria_key *key,
                                     const uint8_t *in, uint8_t *out, size_t nblocks);
aead_status aead_aria_decrypt_blocks(const aead_aria_key *key,
                                     const uint8_t *in, uint8_t *out, size_t nblocks);
```

| 项 | 说明 |
| --- | --- |
| 返回 | `AEAD_OK` |
| 错误 | 分组调用错误，以及 `nblocks * 16` 溢出 `size_t` 时的 `AEAD_ERR_LENGTH_LIMIT` |
| `nblocks == 0` | 成功空操作，仍会校验上下文 |
| 原地 | 支持；部分重叠在首次写入前拒绝 |

实测比 OpenSSL 慢 4.4-5.3 倍；见 `docs/performance.md` §9。

---

## `aead_aria_ecb_encrypt` / `aead_aria_ecb_decrypt`

```c
aead_status aead_aria_ecb_encrypt(const aead_aria_key *key,
                                  const uint8_t *in, size_t len,
                                  uint8_t *out, size_t out_cap);
aead_status aead_aria_ecb_decrypt(const aead_aria_key *key,
                                  const uint8_t *in, size_t len,
                                  uint8_t *out, size_t out_cap);
```

| 项 | 说明 |
| --- | --- |
| 参数 | `len` — 非零 16 的倍数 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_INVALID_ARG`（`len == 0`）、`AEAD_ERR_INCOMPLETE_BLOCK`（`len % 16 != 0`）、`AEAD_ERR_BUFFER_TOO_SMALL`（`out_cap < len`） |

ECB 是确定性的且泄露分组相等性。仅为 KAT 合规与遗留互操作。
