# `aead_aes.h` — AES-128/192/256 分组原语

[English](aead_aes.en.md) | 简体中文

---

## 函数与常量

密钥调度位于 `aead_key`（`aead_common.h`），所以一次 `aead_key_init()` 服务
每个 AES 模式与每个基于 AES 的 AEAD。本头文件中的函数是**纯分组操作**；模式在
`aead_modes.h`，AEAD 构造在 `aead_aead.h`。

**密钥要求**：`key` 必须用 `AEAD_CIPHER_AES_128`、`_192` 或 `_256` 初始化。
其他密码得到 `AEAD_ERR_STATE`。

| 宏 | 值 |
| --- | --- |
| `AEAD_AES_BLOCK_SIZE` | 16 |
| `AEAD_AES_MAX_ROUNDS` | 14 |
| `AEAD_AES_MAX_ROUND_KEYS` | 15 |

---

## `aead_aes_encrypt_block` / `aead_aes_decrypt_block`

```c
aead_status aead_aes_encrypt_block(const aead_key *key,
                                   const uint8_t *in, uint8_t *out);
aead_status aead_aes_decrypt_block(const aead_key *key,
                                   const uint8_t *in, uint8_t *out);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `key` — 已初始化的 AES 密钥上下文；`in` — 16 字节输入；`out` — 16 字节输出 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_OVERLAP`（部分重叠）、`AEAD_ERR_STATE`（非 AES 密钥）、`AEAD_ERR_CTX_CORRUPT`（magic/kind 不匹配）、`AEAD_ERR_ABI_MISMATCH`、`AEAD_ERR_BACKEND_UNAVAILABLE` |
| 就地 | `in == out` 支持；部分重叠是 `AEAD_ERR_OVERLAP` |
| 失败时 | `out` 不被触碰（先算到局部临时区，成功后 `memcpy`） |
| 线程安全 | 是。密钥调度只读（不变式 I8） |
| 常数时间 | 是。AES 便携路径无表（M73 约束），所有后端都是常数时间 |

---

## `aead_aes_encrypt_blocks` / `aead_aes_decrypt_blocks`

```c
aead_status aead_aes_encrypt_blocks(const aead_key *key,
                                    const uint8_t *in, uint8_t *out,
                                    size_t nblocks);
aead_status aead_aes_decrypt_blocks(const aead_key *key,
                                    const uint8_t *in, uint8_t *out,
                                    size_t nblocks);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `in`/`out` — `nblocks * 16` 字节；`nblocks` — 分组数 |
| 返回 | `AEAD_OK` |
| 错误码 | 同单分组，外加 `AEAD_ERR_LENGTH_LIMIT`（`nblocks * 16` 溢出 `size_t`） |
| `nblocks == 0` | 成功的空操作 |
| 就地 | `in == out` 支持；部分重叠被拒绝 |
| 线程安全 | 是 |
| 常数时间 | 是 |

**并行入口点**：AVX2/VAES/AVX-512 与 ARM CE 在这里每次迭代处理多个分组。
对批量加密，它比逐块调用快一个数量级。

---

## `aead_aes_ecb_encrypt` / `aead_aes_ecb_decrypt`

```c
aead_status aead_aes_ecb_encrypt(const aead_key *key,
                                 const uint8_t *in, size_t len,
                                 uint8_t *out, size_t out_cap);
aead_status aead_aes_ecb_decrypt(const aead_key *key,
                                 const uint8_t *in, size_t len,
                                 uint8_t *out, size_t out_cap);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `len` — 必须是 16 的非零倍数；`out_cap` — 必须 ≥ `len` |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INCOMPLETE_BLOCK`（`len % 16 != 0`）、`AEAD_ERR_INVALID_ARG`（`len == 0`）、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_STATE`、`AEAD_ERR_CTX_CORRUPT` |
| 线程安全 | 是 |
| 常数时间 | 是 |

**仅为 KAT 合规与遗留互操作提供；ECB 不是保密模式。** 相同明文分组产生相同
密文分组，攻击者可以识别重复。生产环境请用 AEAD。

---

## 另见

- [`aead_modes.h`](aead_modes.zh.md) — CBC/CFB/OFB/CTR/XTS
- [`aead_common.h`](aead_common.zh.md) — `aead_key`
