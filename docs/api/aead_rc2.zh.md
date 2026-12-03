# `aead_rc2.h` — RC2 分组密码（RFC 2268）

[English](aead_rc2.en.md) | 简体中文

---

## 函数与常量

RC2 是 Ron Rivest 设计的可变密钥长度 64 位分组密码，规范见 RFC 2268。其特点是有
独立的**有效密钥长度**：扩展密钥由 `key_len` 字节导出，再缩减到 `effective_bits`，
后者才决定实际强度。TLS 出口套件曾用 40 位有效密钥
（`AEAD_RC2_TLS_EXPORT_KEY_BITS`）。

RC2 已**过时**。它只出现在 RFC 8996 已退役的出口级 TLS 套件
（`0x0003`-`0x000A`）中。

| 宏 | 值 |
| --- | --- |
| `AEAD_RC2_BLOCK_SIZE` | 8 |
| `AEAD_RC2_MIN_KEY_SIZE` | 1 |
| `AEAD_RC2_MAX_KEY_SIZE` | 128 |
| `AEAD_RC2_MIN_EFFECTIVE_BITS` | 1 |
| `AEAD_RC2_MAX_EFFECTIVE_BITS` | 1024 |
| `AEAD_RC2_TLS_EXPORT_KEY_BITS` | 40 |
| `AEAD_RC2_RK_WORDS` | 64 |
| `AEAD_RC2_KEY_BYTES` | 136 |

---

## `aead_rc2_init`

```c
aead_status aead_rc2_init(aead_rc2_key *ctx, const uint8_t *key,
                          size_t key_len, unsigned effective_bits);
```

| 项 | 说明 |
| --- | --- |
| 参数 | `key_len` 在 1..128；`effective_bits` 在 1..1024 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_KEY_LEN`（任一参数越界） |
| 失败时 | `ctx` 被完全清零，失败的初始化绝不会留下可用的半成品密钥表 |
| 线程安全 | 是 |

### OpenSSL 兼容性警告

**OpenSSL 3.0.13 的 RC2 在有效密钥低于 128 位时不符合 RFC 2268。** 对 RFC 2268
§5 测试向量 1（零密钥、零明文、63 位有效密钥），RFC 值为 `ebb773f993278eff`，
OpenSSL 返回 `93cc73c9f74e3282`；且 OpenSSL 对 `key_len` 8 与 16 输出相同。

本库遵循 **RFC 2268**，其完整的 RFC 2268 §5 向量集（含 63 位与 129 位用例）全部
通过。因此：

- 对任何 `effective_bits < 128`，oracle 必须用 RFC KAT，不能用 OpenSSL。
- 仅在 128 位有效密钥时可用 OpenSSL 做差分 oracle。

---

## `aead_rc2_clear`

```c
void aead_rc2_clear(aead_rc2_key *ctx);
```

清零密钥表。对 `NULL` 安全、重复调用安全。

---

## `aead_rc2_encrypt_block` / `aead_rc2_decrypt_block`

```c
aead_status aead_rc2_encrypt_block(const aead_rc2_key *ctx,
                                   const uint8_t *in, uint8_t *out);
aead_status aead_rc2_decrypt_block(const aead_rc2_key *ctx,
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
| 常数时间 | **否**——见下 |

### 常数时间警告

RC2 不是常数时间，原因具体且可核查：每轮的 **mash** 步执行
`r[i] += k[r[i-1] & 63]`，即以轮状态为索引查 64 字轮密钥数组，访问的缓存行依赖
秘密数据。密钥扩展还用密钥派生字节索引 256 字节 PITABLE。mix 步本身无查表（加法、
与、按固定量旋转）；泄露来自 mash 查表。

---

## `aead_rc2_encrypt_blocks` / `aead_rc2_decrypt_blocks`

```c
aead_status aead_rc2_encrypt_blocks(const aead_rc2_key *ctx,
                                    const uint8_t *in, uint8_t *out, size_t nblocks);
aead_status aead_rc2_decrypt_blocks(const aead_rc2_key *ctx,
                                    const uint8_t *in, uint8_t *out, size_t nblocks);
```

| 项 | 说明 |
| --- | --- |
| 返回 | `AEAD_OK` |
| 错误 | 分组调用错误，以及 `nblocks * 8` 溢出 `size_t` 时的 `AEAD_ERR_LENGTH_LIMIT` |
| `nblocks == 0` | 成功空操作，仍会校验上下文 |
| 原地 | 支持；部分重叠在首次写入前拒绝 |

128 位有效密钥下实测比 OpenSSL 慢 1.6-2.0 倍；见 `docs/performance.md` §9。

---

## `aead_rc2_ecb_encrypt` / `aead_rc2_ecb_decrypt`

```c
aead_status aead_rc2_ecb_encrypt(const aead_rc2_key *ctx,
                                 const uint8_t *in, size_t len,
                                 uint8_t *out, size_t out_cap);
aead_status aead_rc2_ecb_decrypt(const aead_rc2_key *ctx,
                                 const uint8_t *in, size_t len,
                                 uint8_t *out, size_t out_cap);
```

| 项 | 说明 |
| --- | --- |
| 参数 | `len` — 非零 8 的倍数 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_INVALID_ARG`（`len == 0`）、`AEAD_ERR_INCOMPLETE_BLOCK`（`len % 8 != 0`）、`AEAD_ERR_BUFFER_TOO_SMALL`（`out_cap < len`） |

ECB 是确定性的且泄露分组相等性。仅为 KAT 合规与遗留互操作。
