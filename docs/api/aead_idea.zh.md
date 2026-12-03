# `aead_idea.h` — IDEA 分组密码

[English](aead_idea.en.md) | 简体中文

---

## 函数与常量

IDEA（International Data Encryption Algorithm）是 Lai 与 Massey 设计的 64 位
分组密码，128 位密钥、8.5 轮。在 TLS 中仅出现在已过时的 `0x0007`
（IDEA-CBC-SHA）套件，RFC 8996 已退役。

**没有 OpenSSL 参照**：`EVP_CIPHER_fetch(NULL, "IDEA-ECB", ...)` 即使加载 legacy
provider 也返回 `NULL`，因此 OpenSSL 3.0.13 不能作为差分 oracle。正确性用公开
KAT 向量确立。

| 宏 | 值 |
| --- | --- |
| `AEAD_IDEA_BLOCK_SIZE` | 8 |
| `AEAD_IDEA_KEY_SIZE` | 16 |
| `AEAD_IDEA_ROUNDS` | 8（外加最后的半轮） |
| `AEAD_IDEA_SUBKEYS` | 52 |
| `AEAD_IDEA_RK_BYTES` | `AEAD_IDEA_SUBKEYS * 2 * 2` = 208 |
| `AEAD_IDEA_KEY_BYTES` | 216 |

### 密钥表

128 位密钥切成 8 个 16 位字。每取完 8 个子密钥后，**整个 128 位密钥**左旋
**25 位**再切。若每取一个子密钥就旋转（而不是每 8 个一组），会得到完全不同且错误
的密钥表；又因为 IDEA 没有 OpenSSL oracle，只有 KAT 能发现。

---

## `aead_idea_init`

```c
aead_status aead_idea_init(aead_idea_key *ctx, const uint8_t *key, size_t key_len);
```

| 项 | 说明 |
| --- | --- |
| 参数 | `key_len` 必须为 16 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_KEY_LEN` |
| 失败时 | `ctx` 被完全清零 |
| 线程安全 | 是 |

---

## `aead_idea_clear`

```c
void aead_idea_clear(aead_idea_key *ctx);
```

清零上下文。对 `NULL` 安全、重复调用安全。

---

## `aead_idea_encrypt_block` / `aead_idea_decrypt_block`

```c
aead_status aead_idea_encrypt_block(const aead_idea_key *ctx,
                                    const uint8_t *in, uint8_t *out);
aead_status aead_idea_decrypt_block(const aead_idea_key *ctx,
                                    const uint8_t *in, uint8_t *out);
```

| 项 | 说明 |
| --- | --- |
| 参数 | `in`/`out` — 各 8 字节 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_OVERLAP`、`AEAD_ERR_STATE` |
| 原地 | 支持 `in == out`；部分重叠为 `AEAD_ERR_OVERLAP` |
| 失败时 | `out` 不被改动 |
| 线程安全 | 是 |
| 常数时间 | 是——IDEA 只用模运算，无查表 |

**IDEA 是此处唯一常数时间的遗留密码**，因为其轮函数是 16 位字上的加、乘、异或，
没有由秘密索引的内存访问。

---

## `aead_idea_encrypt_blocks` / `aead_idea_decrypt_blocks`

```c
aead_status aead_idea_encrypt_blocks(const aead_idea_key *ctx,
                                     const uint8_t *in, uint8_t *out, size_t nblocks);
aead_status aead_idea_decrypt_blocks(const aead_idea_key *ctx,
                                     const uint8_t *in, uint8_t *out, size_t nblocks);
```

| 项 | 说明 |
| --- | --- |
| 返回 | `AEAD_OK` |
| 错误 | 分组调用错误，以及 `nblocks * 8` 溢出 `size_t` 时的 `AEAD_ERR_LENGTH_LIMIT` |
| `nblocks == 0` | 成功空操作，仍会校验上下文 |
| 原地 | 支持；部分重叠在首次写入前拒绝 |

实测约 28-34 TSC cpb；无 OpenSSL IDEA 可对比。见 `docs/performance.md` §9。

---

## `aead_idea_ecb_encrypt` / `aead_idea_ecb_decrypt`

```c
aead_status aead_idea_ecb_encrypt(const aead_idea_key *ctx,
                                  const uint8_t *in, size_t len,
                                  uint8_t *out, size_t out_cap);
aead_status aead_idea_ecb_decrypt(const aead_idea_key *ctx,
                                  const uint8_t *in, size_t len,
                                  uint8_t *out, size_t out_cap);
```

| 项 | 说明 |
| --- | --- |
| 参数 | `len` — 非零 8 的倍数 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_INVALID_ARG`（`len == 0`）、`AEAD_ERR_INCOMPLETE_BLOCK`（`len % 8 != 0`）、`AEAD_ERR_BUFFER_TOO_SMALL`（`out_cap < len`） |

ECB 是确定性的且泄露分组相等性。仅为 KAT 合规与遗留互操作。
