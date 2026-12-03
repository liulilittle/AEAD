# `aead_des.h` — DES、双密钥 3DES 与三密钥 3DES（FIPS 46-3）

[English](aead_des.en.md) | 简体中文

---

## 函数与常量

单 DES 与两种 3DES 变体，各自独立密钥上下文。这些算法已**过时**，仅为遗留互操作
与 KAT 合规而提供。新协议禁止使用（RFC 8996 在 TLS 中退役 DES/3DES；NIST
SP 800-131A 在 2023 年后禁用）。

每个上下文持有自己的扩展密钥表；不复用 `aead_key`，因为三种变体的密钥表形状不同。

| 宏 | 值 | 含义 |
| --- | --- | --- |
| `AEAD_DES_BLOCK_SIZE` | 8 | 分组字节数 |
| `AEAD_DES_KEY_SIZE` | 8 | 单 DES 密钥 |
| `AEAD_DES_EDE2_KEY_SIZE` | 16 | K1 ‖ K2（K3 = K1） |
| `AEAD_DES_EDE3_KEY_SIZE` | 24 | K1 ‖ K2 ‖ K3 |
| `AEAD_DES_ROUNDS` | 16 | Feistel 轮数 |
| `AEAD_DES_RK_WORDS` | 16 | 每个 DES 密钥表存储的轮密钥字数 |

3DES 组合为 `C = E_K3(D_K2(E_K1(P)))`——**K1 在最内层**。与 NIST CAVP 和
OpenSSL 一致；见 `aead_des_ede3_encrypt_block` 下的说明。

---

## `aead_des_init` / `aead_des_ede2_init` / `aead_des_ede3_init`

```c
aead_status aead_des_init     (aead_des_key      *ctx, const uint8_t *key, size_t key_len);
aead_status aead_des_ede2_init(aead_des_ede2_key *ctx, const uint8_t *key, size_t key_len);
aead_status aead_des_ede3_init(aead_des_ede3_key *ctx, const uint8_t *key, size_t key_len);
```

| 项 | 说明 |
| --- | --- |
| 参数 | `ctx` — 待填上下文；`key` — 原始密钥；`key_len` — 必须等于该变体的密钥长度 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_KEY_LEN` |
| 失败时 | 上下文被**完全清零**；后续分组调用报 `AEAD_ERR_CTX_CORRUPT` |
| 线程安全 | 是（仅写 `ctx`） |

**不拒绝弱密钥。** DES 有 4 个弱密钥与 12 个半弱密钥对；当 `K1 == K2 == K3` 时
3DES 退化为单 DES。FIPS 46-3 未禁止，OpenSSL 默认也不拒绝，在此拒绝会破坏与
遗留对端的字节兼容性。检测是调用方的责任。

---

## `aead_des_clear` / `aead_des_ede2_clear` / `aead_des_ede3_clear`

```c
void aead_des_clear     (aead_des_key      *ctx);
void aead_des_ede2_clear(aead_des_ede2_key *ctx);
void aead_des_ede3_clear(aead_des_ede3_key *ctx);
```

清零密钥表。对 `NULL` 安全、重复调用安全、对已清零上下文安全。清零后分组调用返回
`AEAD_ERR_CTX_CORRUPT`。

---

## `aead_des_encrypt_block` / `aead_des_decrypt_block`（及 EDE2/EDE3 形式）

```c
aead_status aead_des_encrypt_block     (const aead_des_key      *ctx, const uint8_t *in, uint8_t *out);
aead_status aead_des_decrypt_block     (const aead_des_key      *ctx, const uint8_t *in, uint8_t *out);
aead_status aead_des_ede2_encrypt_block(const aead_des_ede2_key *ctx, const uint8_t *in, uint8_t *out);
aead_status aead_des_ede2_decrypt_block(const aead_des_ede2_key *ctx, const uint8_t *in, uint8_t *out);
aead_status aead_des_ede3_encrypt_block(const aead_des_ede3_key *ctx, const uint8_t *in, uint8_t *out);
aead_status aead_des_ede3_decrypt_block(const aead_des_ede3_key *ctx, const uint8_t *in, uint8_t *out);
```

| 项 | 说明 |
| --- | --- |
| 参数 | `ctx` — 已初始化密钥；`in` — 8 字节输入；`out` — 8 字节输出 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_OVERLAP`、`AEAD_ERR_CTX_CORRUPT` |
| 原地 | 支持 `in == out`；部分重叠为 `AEAD_ERR_OVERLAP` |
| 失败时 | `out` 不被改动 |
| 线程安全 | 是（密钥表只读） |
| 常数时间 | 见下 |

### 常数时间警告

**便携 DES 路径使用 S 盒查表，不是常数时间。** 表索引依赖秘密中间状态。x86-64 与
AArch64 均无 DES 硬件后端。禁止在攻击者可观测缓存时序的场景使用 DES；DES 的 56 位
密钥空间不足以抵抗穷举。

---

## `aead_des_ede3_encrypt_blocks` / `aead_des_ede3_decrypt_blocks`

```c
aead_status aead_des_ede3_encrypt_blocks(const aead_des_ede3_key *ctx,
                                         const uint8_t *in, uint8_t *out, size_t nblocks);
aead_status aead_des_ede3_decrypt_blocks(const aead_des_ede3_key *ctx,
                                         const uint8_t *in, uint8_t *out, size_t nblocks);
```

| 项 | 说明 |
| --- | --- |
| 参数 | `nblocks` — 8 字节分组数 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_OVERLAP`、`AEAD_ERR_CTX_CORRUPT`、`AEAD_ERR_LENGTH_LIMIT`（`nblocks * 8` 溢出 `size_t`） |
| `nblocks == 0` | 成功空操作，仍会校验上下文 |
| 原地 | 支持 `in == out`；部分重叠在**首次写入前**拒绝 |

逐块处理。OpenSSL 使用位切片实现，快 **14-16 倍**；见 `docs/performance.md` §9。

---

## `aead_des_ede3_ecb_encrypt` / `aead_des_ede3_ecb_decrypt`

```c
aead_status aead_des_ede3_ecb_encrypt(const aead_des_ede3_key *ctx,
                                      const uint8_t *in, size_t len,
                                      uint8_t *out, size_t out_cap);
aead_status aead_des_ede3_ecb_decrypt(const aead_des_ede3_key *ctx,
                                      const uint8_t *in, size_t len,
                                      uint8_t *out, size_t out_cap);
```

| 项 | 说明 |
| --- | --- |
| 参数 | `len` — 字节长度，必须为非零 8 的倍数 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_INVALID_ARG`（`len == 0`）、`AEAD_ERR_INCOMPLETE_BLOCK`（`len % 8 != 0`）、`AEAD_ERR_BUFFER_TOO_SMALL`（`out_cap < len`），以及分组调用错误 |

ECB 是确定性的且泄露分组相等性。仅为 KAT 合规与遗留互操作存在，**绝不用于新的
机密数据**。
