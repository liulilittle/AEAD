# `aead_seed.h` — SEED 分组密码（RFC 4269）

[English](aead_seed.en.md) | 简体中文

---

## 函数与常量

SEED 是韩国 128 位分组密码，128 位密钥、16 轮，RFC 4269 标准化。出现在 TLS
套件 `0x0096`/`0x0097`（SEED-CBC）与 `0xC09C`-`0xC09F`。密钥表存放于
`aead_seed_key`，与 `aead_key` 独立。

SEED 密钥表用 G 函数从 128 位密钥导出 32 个轮密钥；混合常量是字节值
`m0=0xFC, m1=0xF3, m2=0xCF, m3=0x3F`（RFC 4269 §3.1），**不是** 32 位字。
写错会得到一个看起来合理、只在 KAT 下失败的密钥表。

| 宏 | 值 |
| --- | --- |
| `AEAD_SEED_BLOCK_SIZE` | 16 |
| `AEAD_SEED_KEY_SIZE` | 16 |
| `AEAD_SEED_ROUNDS` | 16 |
| `AEAD_SEED_ROUND_KEYS` | 32 |
| `AEAD_SEED_RK_BYTES` | 128 |

---

## `aead_seed_init`

```c
aead_status aead_seed_init(aead_seed_key *ctx, const uint8_t *key, size_t key_len);
```

| 项 | 说明 |
| --- | --- |
| 参数 | `key_len` 必须为 16 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_KEY_LEN` |
| 失败时 | **整个上下文被清零**（这是有文档保证的契约） |
| 线程安全 | 是 |

由于初始化失败会清零上下文，调用方若要在同一上下文重试，必须重新调用
`aead_seed_init`；不能复用该上下文中原有已有效的密钥表。失败后调用分组函数返回
`AEAD_ERR_CTX_CORRUPT`。

---

## `aead_seed_clear`

```c
void aead_seed_clear(aead_seed_key *ctx);
```

清零上下文。对 `NULL` 安全、重复调用安全。

---

## `aead_seed_encrypt_block` / `aead_seed_decrypt_block`

```c
aead_status aead_seed_encrypt_block(const aead_seed_key *ctx,
                                    const uint8_t *in, uint8_t *out);
aead_status aead_seed_decrypt_block(const aead_seed_key *ctx,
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
| 常数时间 | **否**——S 盒由秘密数据索引 |

---

## `aead_seed_encrypt_blocks` / `aead_seed_decrypt_blocks`

```c
aead_status aead_seed_encrypt_blocks(const aead_seed_key *ctx,
                                     const uint8_t *in, uint8_t *out, size_t nblocks);
aead_status aead_seed_decrypt_blocks(const aead_seed_key *ctx,
                                     const uint8_t *in, uint8_t *out, size_t nblocks);
```

| 项 | 说明 |
| --- | --- |
| 返回 | `AEAD_OK` |
| 错误 | 分组调用错误，以及 `nblocks * 16` 溢出 `size_t` 时的 `AEAD_ERR_LENGTH_LIMIT` |
| `nblocks == 0` | 成功空操作，仍会校验上下文 |
| 原地 | 支持；部分重叠在首次写入前拒绝 |

实测比 OpenSSL 慢 2.0-2.3 倍；见 `docs/performance.md` §9。

---

## `aead_seed_ecb_encrypt` / `aead_seed_ecb_decrypt`

```c
aead_status aead_seed_ecb_encrypt(const aead_seed_key *ctx,
                                  const uint8_t *in, size_t len,
                                  uint8_t *out, size_t out_cap);
aead_status aead_seed_ecb_decrypt(const aead_seed_key *ctx,
                                  const uint8_t *in, size_t len,
                                  uint8_t *out, size_t out_cap);
```

| 项 | 说明 |
| --- | --- |
| 参数 | `len` — 非零 16 的倍数 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_INVALID_ARG`（`len == 0`）、`AEAD_ERR_INCOMPLETE_BLOCK`（`len % 16 != 0`）、`AEAD_ERR_BUFFER_TOO_SMALL`（`out_cap < len`） |

ECB 是确定性的且泄露分组相等性。仅为 KAT 合规与遗留互操作。
