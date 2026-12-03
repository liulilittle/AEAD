# `aead_modes.h` — 分组模式、XTS、CMAC、GHASH、POLYVAL

[English](aead_modes.en.md) | 简体中文

---

## 函数与常量

覆盖 AES-128/192/256 与 SM4 的：ECB、CBC、CFB128、OFB、CTR、XTS，外加
CMAC、GHASH 与 POLYVAL。

### 合并决策

- **一个流式上下文服务任意 128 位密码的 ECB/CBC/CFB128/OFB/CTR**：模式与方向
  在 init 时锁存，所以通用代码可以把模式当作数据来选择。
- **同时提供方向在名字里的形式**：一个转置的 `aead_dir` 枚举会静默编译，而
  名字无法转置。枚举形式保留给运行时分派路径。
- **每个写输出的函数都有 `out_cap`**，把调用方的缓冲区大小不匹配变成
  `AEAD_ERR_BUFFER_TOO_SMALL` 而不是溢出。
- **没有隐式填充**：不带 `AEAD_FLAG_NO_PADDING` 的 ECB/CBC 使用 PKCS#7，填充
  oracle 通过返回 `AEAD_ERR_AUTH_FAILED` 加常数时间检查来避免。带该标志时，
  残余块是 `AEAD_ERR_INCOMPLETE_BLOCK`。
- **XTS 只接受 128 位数据单元索引**。不透明的 16 字节 tweak 路径已被移除：
  调用方提供的 tweak 会招致跨数据单元重用，从而泄露扇区之间的明文相等性。

---

## 流式上下文 `aead_stream_ctx`

```c
#define AEAD_STREAM_CTX_BYTES       448u
#define AEAD_STREAM_CTX_ALIGN       64u

typedef struct aead_stream_ctx {
    AEAD_ALIGN(AEAD_STREAM_CTX_ALIGN) uint8_t opaque[AEAD_STREAM_CTX_BYTES];
} aead_stream_ctx;
```

**上下文布局（448 字节，64 对齐）**：头部 16 | 内嵌 `aead_key` 384 | IV /
反馈寄存器 16 | 部分块缓冲区 16 | 字节计数器 8 | 位置/flags 8 | 填充 0。

**密钥在 init 时被复制进上下文**，所以调用方可以立即清除源 `aead_key`。复制而
不是引用，正是让库能在流式操作进行中清除密钥、并让上下文无指针（不变式 I2）的
原因。

### `aead_stream_init`

```c
aead_status aead_stream_init(aead_stream_ctx *ctx,
                             const aead_key *key,
                             aead_mode mode,
                             aead_dir dir,
                             const uint8_t *iv, size_t iv_len,
                             uint32_t flags);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `ctx` — 调用方存储，≥ 448 字节，64 对齐，入口内容被忽略；`key` — 已初始化的 `aead_key`，其调度被复制；`mode` — `AEAD_MODE_ECB`、`_CBC`、`_CFB128`、`_OFB` 或 `_CTR`（其他是 `AEAD_ERR_NOT_SUPPORTED`，AEAD 模式请用 `aead_aead.h`）；`dir` — `AEAD_ENCRYPT` 或 `AEAD_DECRYPT`（CFB/OFB/CTR 两个方向字节相同，参数存在是为了统一性并被验证）；`iv` — 仅当 `iv_len == 0` 时可为 NULL。必需：ECB 为 0，CBC/CFB128/OFB/CTR 为 16。ECB 时非 NULL iv 或非零 `iv_len` 是 `AEAD_ERR_INVALID_ARG`（静默忽略会掩盖调用方缺陷）；`flags` — `AEAD_FLAG_NO_PADDING` / `AEAD_FLAG_CTR_LOW32`，未知位是 `AEAD_ERR_INVALID_ARG`。锁存，之后不可更改 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_NOT_SUPPORTED`、`AEAD_ERR_INVALID_ARG`、`AEAD_ERR_NONCE_LEN`、`AEAD_ERR_KEY_LEN`、`AEAD_ERR_STATE`、`AEAD_ERR_BACKEND_UNAVAILABLE` |
| 失败时 | 上下文被清零 |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_stream_init_encrypt` / `aead_stream_init_decrypt`

```c
aead_status aead_stream_init_encrypt(aead_stream_ctx *ctx,
                                     const aead_key *key,
                                     aead_mode mode,
                                     const uint8_t *iv, size_t iv_len,
                                     uint32_t flags);
aead_status aead_stream_init_decrypt(aead_stream_ctx *ctx,
                                     const aead_key *key,
                                     aead_mode mode,
                                     const uint8_t *iv, size_t iv_len,
                                     uint32_t flags);
```

**推荐的**方向在名字里的形式。参数、返回、错误码、线程安全与常数时间性质与
`aead_stream_init` 相同（方向被名字固定）。

### `aead_stream_update`

```c
aead_status aead_stream_update(aead_stream_ctx *ctx,
                               const uint8_t *in, size_t len,
                               uint8_t *out, size_t out_cap,
                               size_t *out_len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `len` — 任意分片长度，含 0 和非 16 倍数；`out_cap` — 必须 ≥ `len`；`out_len` — 输出，**不得为 NULL** |
| 返回 | `AEAD_OK`。`*out_len` 总是 ≤ `len`；除带填充的 ECB/CBC（最多扣留 15 字节）与 XTS（最多扣留 32 字节）外，等于 `len` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_OVERLAP`、`AEAD_ERR_STATE`、`AEAD_ERR_COUNTER_EXHAUSTED`、`AEAD_ERR_LENGTH_LIMIT` |
| `out_cap < len` | `AEAD_ERR_BUFFER_TOO_SMALL`，什么都不写 |
| NULL 规则 | `in` 与 `out` 仅当 `len == 0` 时可为 NULL |
| 就地 | `in == out` 支持；部分重叠是 `AEAD_ERR_OVERLAP` |
| `update(0)` | 纯空操作：验证、设 `*out_len = 0`、**不**推进阶段（不变式 I7） |
| 错误影响 | `NULL_PTR`、`BUFFER_TOO_SMALL`、`OVERLAP` 后上下文仍可用，可重试。`STATE`、`COUNTER_EXHAUSTED`、`LENGTH_LIMIT` 后进入失败状态，直到被清除前每次调用返回 `AEAD_ERR_STATE` |
| 计数器耗尽 | 在写入第一个字节之前检测，所以每次错误时 `out` 都不被触碰 |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_stream_final`

```c
aead_status aead_stream_final(aead_stream_ctx *ctx,
                              uint8_t *out, size_t out_cap,
                              size_t *out_len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `out` — 输出 0..16 个尾随字节；`out_len` — 输出 |
| 返回 | `AEAD_OK` |
| PKCS#7 加密 | 写入 1..16 个填充字节；对有效上下文永不失败 |
| PKCS#7 解密 | **常数时间**验证填充；坏填充返回 `AEAD_ERR_AUTH_FAILED` 并清零 `out` 与上下文 |
| 带 `AEAD_FLAG_NO_PADDING` 或 CFB/OFB/CTR | 非零残余返回 `AEAD_ERR_INCOMPLETE_BLOCK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_STATE`、`AEAD_ERR_INCOMPLETE_BLOCK`、`AEAD_ERR_AUTH_FAILED` |
| 线程安全 | 每对象安全 |
| 常数时间 | 是（填充验证是常数时间） |

**填充 oracle 的避免**：坏填充返回的错误码与 MAC 失败相同（`AEAD_ERR_AUTH_FAILED`），
所以调用方无法通过区分两者意外构造填充 oracle。

### `aead_stream_clear`

```c
void aead_stream_clear(aead_stream_ctx *ctx);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `ctx` — NULL 安全 |
| 返回 | 无。清除上下文，包括内嵌调度 |
| 错误码 | 无 |
| 幂等性 | 对 NULL 安全、两次安全、对全零块安全 |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_stream_mode`

```c
aead_mode aead_stream_mode(const aead_stream_ctx *ctx);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | init 时锁存的模式；未初始化上下文返回 `AEAD_MODE_NONE` |
| 错误码 | 无 |
| 线程安全 | 是（只读） |
| 常数时间 | 是 |

### `aead_ctr_remaining`

```c
#define AEAD_CTR_REMAINING_UNLIMITED (~(uint64_t)0)
uint64_t aead_ctr_remaining(const aead_stream_ctx *ctx);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | CTR：计数器回绕前精确的剩余字节数。非 CTR：`AEAD_CTR_REMAINING_UNLIMITED`。无效上下文：0，可以区分，因为 `aead_stream_mode()` 返回 `AEAD_MODE_NONE` |
| 错误码 | 无 |
| 线程安全 | 是（只读） |
| 常数时间 | 是 |

---

## 一次性模式包装（统一签名家族）

```c
typedef aead_status (*aead_mode_fn)(const aead_key *key,
                                    const uint8_t *iv, size_t iv_len,
                                    const uint8_t *in, size_t len,
                                    uint8_t *out, size_t out_cap,
                                    size_t *out_len);
```

每个一次性模式函数都有
`(const aead_key *key, const uint8_t *iv, size_t iv_len, const uint8_t *in,
size_t len, uint8_t *out, size_t out_cap, size_t *out_len)`，所以
`aead_mode_fn` 可以持有其中任意一个。

`out_cap` 必须 ≥ `len + (padded ? 16 : 0)`。`out_len` 接收实际写入的字节数。
`*out_len` 只在 `AEAD_OK` 时有意义。

| 函数 | 说明 |
| --- | --- |
| `aead_ecb_encrypt` / `aead_ecb_decrypt` | ECB，带 PKCS#7（除非 `NO_PADDING`） |
| `aead_cbc_encrypt` / `aead_cbc_decrypt` | CBC，带 PKCS#7（除非 `NO_PADDING`） |
| `aead_cfb128_encrypt` / `aead_cfb128_decrypt` | CFB128 |
| `aead_ofb_crypt` | OFB（两方向相同） |
| `aead_ctr_crypt` | CTR（两方向相同） |

所有函数的错误码与 `aead_stream_update` / `aead_stream_final` 一致，外加
`AEAD_ERR_STATE`（模式不匹配）与 `AEAD_ERR_INCOMPLETE_BLOCK`（无填充时的残余
块）。线程安全（密钥上下文只读），常数时间。

### `aead_mode_oneshot`

```c
aead_status aead_mode_oneshot(aead_mode mode, aead_dir dir,
                              const aead_key *key,
                              const uint8_t *iv, size_t iv_len,
                              const uint8_t *in, size_t len,
                              uint8_t *out, size_t out_cap,
                              size_t *out_len,
                              uint32_t flags);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `mode` — ECB/CBC/CFB128/OFB/CTR；`dir` — 方向；`flags` — 同 `aead_stream_init` |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NOT_SUPPORTED`（`AEAD_MODE_XTS`，请用 XTS API；AEAD 模式，请用 `aead_aead.h`），外加上述 |
| 线程安全 | 是 |
| 常数时间 | 是 |

---

## XTS（IEEE 1619-2007，带密文窃取）

> **XTS 不提供任何认证。**
> 修改后的密文会解密出修改后的明文，**没有任何错误**。在需要完整性的地方不要
> 用 XTS；用 AEAD。

```c
#define AEAD_XTS_CTX_BYTES          896u
#define AEAD_XTS_CTX_ALIGN          64u
#define AEAD_XTS_MIN_BYTES          16u
#define AEAD_XTS_MAX_BYTES          (16u * 1024u * 1024u)   /* 16 MiB */
```

**上下文布局（896 字节，64 对齐）**：头部 16 | key1 调度 384 | key2 调度 384 |
tweak（T）16 | 扣留缓冲区（2 块）32 | 单元长度 8 | 已处理字节 8 | 位置/flags 8 |
填充 48。

### `aead_xts_init`

```c
aead_status aead_xts_init(aead_xts_ctx *ctx,
                          const aead_key *key1,
                          const aead_key *key2,
                          aead_dir dir,
                          uint64_t unit_idx, uint64_t unit_idx_high,
                          size_t unit_len,
                          uint32_t flags);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `key1`、`key2` — 两个独立的、同一 128 位密码的已初始化 `aead_key`。相同的调度是 `AEAD_ERR_INVALID_ARG`（常数时间比较）；用同一个密钥做两半会使 XTS 崩溃（IEEE 1619 5.3.5）；`dir` — 方向；`unit_idx` — 128 位数据单元号的**低 64 位**。**该值即 tweak 输入**：它被小端编码进 16 字节 tweak 值。无独立的 tweak 参数，tweak 由 unit_idx 唯一确定；`unit_idx_high` — 数据单元号的**高 64 位**，几乎总是 0；`unit_len` — 本数据单元总长度。必须 ≥ 16 且 ≤ `AEAD_XTS_MAX_BYTES`。**必须事先给出**，因为密文窃取会改变最后两个块；`flags` — 必须是 `AEAD_FLAG_NONE` |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_DATA_UNIT_LEN`、`AEAD_ERR_INVALID_ARG`、`AEAD_ERR_STATE`、`AEAD_ERR_NOT_SUPPORTED`、`AEAD_ERR_BACKEND_UNAVAILABLE` |
| 失败时 | 上下文被清零 |
| 线程安全 | 每对象安全 |
| 常数时间 | 密钥相等性比较是常数时间 |

### `aead_xts_init_encrypt` / `aead_xts_init_decrypt`

**推荐的**方向在名字里的形式。参数、返回、错误码同上（方向被名字固定）。

### `aead_xts_update`

```c
aead_status aead_xts_update(aead_xts_ctx *ctx,
                            const uint8_t *in, size_t len,
                            uint8_t *out, size_t out_cap,
                            size_t *out_len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `len` — 本数据单元的字节；`out_cap` — 必须 ≥ `len` |
| 返回 | `AEAD_OK`。输出最多延迟 32 字节，以便最后两个块能用密文窃取处理 |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_OVERLAP`、`AEAD_ERR_STATE`、`AEAD_ERR_DATA_UNIT_LEN`（喂入超过 `unit_len`） |
| `*out_len` | ≤ `len` |
| 就地 | `in == out` 支持 |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_xts_final`

```c
aead_status aead_xts_final(aead_xts_ctx *ctx,
                           uint8_t *out, size_t out_cap,
                           size_t *out_len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `out` — 输出最后 1..32 字节 |
| 返回 | `AEAD_OK`。`unit_len` 不是 16 的倍数时应用密文窃取 |
| 保证 | **所有 `update()` 与 `final()` 的 `out_len` 之和等于 `unit_len`** |
| 错误码 | `AEAD_ERR_STATE`（喂入少于 `unit_len` 字节，或 `final()` 已调用过）、`AEAD_ERR_NULL_PTR`、`AEAD_ERR_BUFFER_TOO_SMALL` |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_xts_encrypt_unit` / `aead_xts_decrypt_unit`

```c
aead_status aead_xts_encrypt_unit(const aead_key *key1,
                                  const aead_key *key2,
                                  uint64_t unit_idx,
                                  uint64_t unit_idx_high,
                                  const uint8_t *in, size_t len,
                                  uint8_t *out, size_t out_cap);
aead_status aead_xts_decrypt_unit(const aead_key *key1,
                                  const aead_key *key2,
                                  uint64_t unit_idx,
                                  uint64_t unit_idx_high,
                                  const uint8_t *in, size_t len,
                                  uint8_t *out, size_t out_cap);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `len` — 必须满足 `unit_len` 规则（≥ 16，≤ 16 MiB）；`out_cap` — 必须 ≥ `len` |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_DATA_UNIT_LEN`、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_OVERLAP`、`AEAD_ERR_INVALID_ARG`（两个密钥相同） |
| 就地 | `in == out` 支持 |
| 线程安全 | 是 |
| 常数时间 | 是 |

### `aead_xts_clear`

```c
void aead_xts_clear(aead_xts_ctx *ctx);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `ctx` — NULL 安全 |
| 返回 | 无。清除两个调度与所有中间状态 |
| 错误码 | 无 |
| 幂等性 | 对 NULL 安全、两次安全 |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

---

## CMAC（NIST SP 800-38B）

```c
#define AEAD_CMAC_CTX_BYTES         448u
#define AEAD_CMAC_CTX_ALIGN         64u
```

**上下文布局（448 字节，64 对齐）**：头部 16 | `aead_key` 384 | CBC 状态 16 |
缓冲区 16 | 计数 8 | flags 4 | 填充 4。

K1 与 K2 在 init 时立即计算（它们住在 `aead_key` 上下文里），所以 `final` 除
最后一步 CBC 外不执行任何 AES 调用。

### `aead_cmac_init`

```c
aead_status aead_cmac_init(aead_cmac_ctx *ctx, const aead_key *key);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `key` — 必须是 AES 或 SM4 上下文 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_STATE`（非 AES/SM4）、`AEAD_ERR_CTX_CORRUPT` |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_cmac_update`

```c
aead_status aead_cmac_update(aead_cmac_ctx *ctx,
                             const uint8_t *data, size_t len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `data` — 任意长度，含 0 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_STATE`、`AEAD_ERR_CTX_CORRUPT` |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_cmac_final`

```c
aead_status aead_cmac_final(aead_cmac_ctx *ctx,
                            uint8_t *tag, size_t tag_len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `tag_len` — 1..16；截断取最左字节（SP 800-38B 6.3） |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_TAG_LEN`、`AEAD_ERR_STATE` |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_cmac`（一次性）

```c
aead_status aead_cmac(const aead_key *key,
                      const uint8_t *data, size_t len,
                      uint8_t *tag, size_t tag_len);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_TAG_LEN`、`AEAD_ERR_STATE` |
| 线程安全 | 是 |
| 常数时间 | 是 |

### `aead_cmac_clear`

```c
void aead_cmac_clear(aead_cmac_ctx *ctx);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | NULL 安全 |
| 返回 | 无 |
| 错误码 | 无 |
| 幂等性 | 对 NULL 安全、两次安全 |
| 常数时间 | 是 |

---

## GHASH（SP 800-38D）与 POLYVAL（RFC 8452）

```c
#define AEAD_GHASH_CTX_BYTES        320u
#define AEAD_GHASH_CTX_ALIGN        64u
#define AEAD_POLYVAL_CTX_BYTES      320u
#define AEAD_POLYVAL_CTX_ALIGN      64u
```

**两个上下文都是 320 字节，64 对齐**：头部 16 | H 16 | 4 位表 256 | 状态 16 |
长度 8 | 填充 8。

**256 字节表是 16 项 × 16 字节**：表驱动的 soft 后端与 PCLMULQDQ 用于短输入的
标准 4 位窗口表。它在 init 时填一次，之后永不改变，GHASH 因此可按上下文
重入的原因。

### `aead_ghash_init`

```c
aead_status aead_ghash_init(aead_ghash_ctx *ctx, const uint8_t h[16]);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `h` — 16 字节哈希子密钥 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR` |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_ghash_update`

```c
aead_status aead_ghash_update(aead_ghash_ctx *ctx,
                              const uint8_t *data, size_t len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `data` — 任意长度 |
| 返回 | `AEAD_OK`。GCM 语义：尾随的部分块在内部补零并计入长度累加器 |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_STATE`、`AEAD_ERR_CTX_CORRUPT` |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

**GCM 自身使用此入口点。** 想要"恰好这些块的 GHASH，否则报错"的调用方
必须用 `aead_ghash_update_strict()`，因为在一个原语上静默补零正是"对错误的东西
做 GHASH"这类缺陷存活的方式。

### `aead_ghash_update_strict`

```c
aead_status aead_ghash_update_strict(aead_ghash_ctx *ctx,
                                     const uint8_t *data, size_t len);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_LENGTH_LIMIT`（`len` 不是 16 的倍数，而不是补零）、`AEAD_ERR_NULL_PTR`、`AEAD_ERR_STATE` |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_ghash_final`

```c
aead_status aead_ghash_final(aead_ghash_ctx *ctx, uint8_t out[16]);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `out` — 16 字节当前 GHASH 值 |
| 返回 | `AEAD_OK`。上下文保持已终结；后续 `update()` 返回 `AEAD_ERR_STATE` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_STATE` |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_ghash_clear`

```c
void aead_ghash_clear(aead_ghash_ctx *ctx);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | NULL 安全 |
| 返回 | 无 |
| 错误码 | 无 |
| 幂等性 | 对 NULL 安全、两次安全 |
| 常数时间 | 是 |

### `aead_ghash`（一次性）

```c
aead_status aead_ghash(const uint8_t h[16],
                       const uint8_t *aad, size_t aad_len,
                       const uint8_t *ct, size_t ct_len,
                       uint8_t out[16]);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `aad` / `ct` — 在长度为 0 时可为 NULL |
| 返回 | `AEAD_OK`。对 AAD 与密文做完整的 GCM 式 GHASH，含 64 位大端长度块 |
| 错误码 | `AEAD_ERR_NULL_PTR` |
| 线程安全 | 是（无状态） |
| 常数时间 | 是 |

**性能说明（当前状态）**：本函数走 `aead_mac_api.c` 中的 `aead_ghash_soft()`
路径，实测约 326 cpb。后端分派表里有 GHASH 项（AVX-512/GFNI 约 0.24 cpb），
但本一次性入口没有使用它。**当前实现存在此缺口。**

### `aead_ghash_mul`

```c
aead_status aead_ghash_mul(const uint8_t h[16], const uint8_t x[16],
                           uint8_t out[16]);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | `AEAD_OK`。GCM 位序下的单次 GF(2^128) 乘法：`out = X * H` |
| 错误码 | `AEAD_ERR_NULL_PTR` |
| 线程安全 | 是 |
| 常数时间 | 是 |

### `aead_ghash_mulx` / `aead_polyval_mulx`

```c
void aead_ghash_mulx(uint8_t block[16]);
void aead_polyval_mulx(uint8_t block[16]);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `block` — 16 字节，就地操作 |
| 返回 | 无 |
| 错误码 | 无 |
| 为什么公开 | RFC 8452 规范性地定义了它们，测试向量直接检验它们 |
| 线程安全 | 由调用方保证 |
| 常数时间 | 是 |

### `aead_polyval_init` / `aead_polyval_update` / `aead_polyval_final`

```c
aead_status aead_polyval_init(aead_polyval_ctx *ctx, const uint8_t h[16]);
aead_status aead_polyval_update(aead_polyval_ctx *ctx,
                                const uint8_t *data, size_t len);
aead_status aead_polyval_final(aead_polyval_ctx *ctx, uint8_t out[16]);
void aead_polyval_clear(aead_polyval_ctx *ctx);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `h` — 16 字节哈希密钥；`data` — 任意长度 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_STATE`、`AEAD_ERR_CTX_CORRUPT` |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_polyval`（一次性）

```c
aead_status aead_polyval(const uint8_t h[16],
                         const uint8_t *data, size_t len,
                         uint8_t out[16]);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | `AEAD_OK`。对最后的部分块补零（RFC 8452） |
| 错误码 | `AEAD_ERR_NULL_PTR` |
| 线程安全 | 是 |
| 常数时间 | 是 |

### `aead_polyval_mul`

```c
aead_status aead_polyval_mul(const uint8_t h[16], const uint8_t x[16],
                             uint8_t out[16]);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | `AEAD_OK`。POLYVAL 位序下的单次 GF(2^128) 乘法：`out = X * H` |
| 关系 | `POLYVAL(H, X_1, ..., X_n) = ByteReverse(GHASH(mulX_GHASH(ByteReverse(H)), ByteReverse(X_1), ..., ByteReverse(X_n)))` |
| 常见缺陷 | **不做字节反转与 mulX 调整而复用 GHASH 例程来实现 POLYVAL，会产出一个只在 RFC 8452 向量上失败的标签** |
| 错误码 | `AEAD_ERR_NULL_PTR` |
| 线程安全 | 是 |
| 常数时间 | 是 |

---

## PKCS#7 填充（显式，从不在模式内部隐式）

### `aead_pkcs7_pad_len`

```c
size_t aead_pkcs7_pad_len(size_t len);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | 总是 1..16：`len` 已是 16 的倍数时也加一个完整块 |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 是 |

### `aead_pkcs7_pad`

```c
aead_status aead_pkcs7_pad(uint8_t *buf, size_t cap, size_t len,
                           size_t *out_len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `cap` — 必须 ≥ `len + pad_len` |
| 返回 | `AEAD_OK`。写入 1..16 个填充字节 |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_BUFFER_TOO_SMALL` |
| 线程安全 | 由调用方保证 |
| 常数时间 | 是 |

### `aead_pkcs7_unpad`

```c
aead_status aead_pkcs7_unpad(const uint8_t *buf, size_t len,
                             size_t *out_len);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | `AEAD_OK`。验证并剥离填充 |
| 错误码 | `AEAD_ERR_AUTH_FAILED`（填充畸形）、`AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG` |
| 常数时间 | **是**（对填充内容） |
| 为什么用 `AUTH_FAILED` | 刻意与 MAC 失败用**同一个**错误码，所以调用方无法通过区分两者意外构造填充 oracle |

---

## 另见

- [`aead_aead.h`](aead_aead.zh.md) — AEAD 构造
- [`aead_aes.h`](aead_aes.zh.md) / [`aead_sm4.h`](aead_sm4.zh.md) — 分组原语
- [guide/security.zh.md](../guide/security.zh.md) — XTS 无认证的后果
