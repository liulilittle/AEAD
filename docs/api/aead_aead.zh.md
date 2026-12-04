# `aead_aead.h` — 带关联数据的认证加密

[English](aead_aead.en.md) | 简体中文

---

## 函数与常量

构造：AES-GCM（SP 800-38D）、AES-CCM（SP 800-38C）、AES-EAX、AES-OCB
（RFC 7253）、AES-SIV（RFC 5297）、AES-GCM-SIV（RFC 8452）、SM4-GCM、
SM4-CCM、ChaCha20-Poly1305 与 XChaCha20-Poly1305（RFC 8439）。

### 三层结构

1. **`aead_seal()` / `aead_open()`** 加参数结构：一个签名覆盖每个模式，包括
   两密钥 SIV 构造。通用代码与在运行时选择 AEAD 的协议实现调用这两个入口。
2. **`aead_<alg>_seal()` / `aead_<alg>_open()`**：统一的 11 参数形状，所以
   一个函数指针 typedef 描述整个家族，参数转置在多数情况下是编译错误。
3. **每模式流式上下文**，因为 4 GiB 消息无法装进一个缓冲区。每个模式有自己的
   上下文类型（512/512/576/576/256 字节），**不是**一个按最坏情况定大小的
   union：一个 GCM 流花 512 字节，而不是 3648。

**SIV 与 GCM-SIV 只有一次性 API。** 两者的标签都由整个明文算出，所以增量 API
将不得不缓冲整条消息，与"不分配"的设计矛盾。没有流式函数是表达这一点的诚实
方式。

### Nonce 规则（按算法强制，从不猜测）

| 模式 | 允许的 nonce 长度 |
| --- | --- |
| AES-GCM / SM4-GCM | 1 .. 2^32-1 字节；12 是快路径（无 GHASH pass） |
| AES-CCM / SM4-CCM | 7 .. 13 字节（L = 15 - nonce_len，所以 2 ≤ L ≤ 8） |
| AES-EAX | 1 .. 2^32-1 字节 |
| AES-OCB | 1 .. 15 字节（RFC 7253：最多 120 位） |
| AES-SIV | 任意长度，含 0（nonce 是最后一个 AD 分量；0 表示确定性 SIV） |
| AES-GCM-SIV | 恰好 12 字节（RFC 8452 固定 N_MIN = N_MAX = 12） |
| ChaCha20-Poly1305 | 恰好 12 字节 |
| XChaCha20-Poly1305 | 恰好 24 字节 |

### 标签规则（仅结构有效性；见下）

| 模式 | 允许的标签长度 |
| --- | --- |
| GCM / SM4-GCM | 4, 8, 12, 13, 14, 15, 16 |
| CCM / SM4-CCM | 4, 6, 8, 10, 12, 14, 16 |
| EAX | 1 .. 16 |
| OCB | 8 .. 16 |
| SIV | 仅 16 |
| GCM-SIV | 仅 16 |
| ChaCha20-Poly1305 | 仅 16 |

GCM 集合**恰好**是 SP 800-38D 第 5.2.1.2 节的定义。接受 4..16 会引入 5、6、7、
9、10、11 字节标签，而没有任何合规对端接受它们。

**结构合法不等于安全。** `aead_tag_len_valid()` 回答的是"算法是否定义了该
长度"，不是"该长度是否是好主意"。T 字节标签每次尝试最多给出 2^(-8T) 的伪造
概率。对小于 12 字节的 GCM 标签，SP 800-38D 第 8.3 节还要求调用方限制失败
验证次数、限制消息长度、限制每密钥调用次数。这些义务属于调用方，因为本库是
无状态的。`aead_tag_len_safe()` 报告推荐值。

### 失败时的输出缓冲区状态

- **一次性解密返回 `AEAD_ERR_AUTH_FAILED`**：调用方的**整个** `out[0 ..
  out_cap)` 范围在返回前被清零（除非 `AEAD_FLAG_VERIFY_ONLY`，此时没有写入
  任何东西）。清零 `out_cap` 而不是 `in_len`，也清除了同一缓冲区中上一次操作
  残留的明文，否则观察者可能从残留字节恢复明文。
- **任何其他错误**：`out` 不被触碰，一个字节都不写，因为所有参数与上限验证都
  发生在第一次写入之前。
- **流式解密无法清零已经输出的内容。** 它的 final 调用是权威的；调用方必须在
  失败时丢弃明文。要在有界内存下安全，请用逐记录标签（每条记录一次一次性
  调用）或 `AEAD_FLAG_VERIFY_ONLY` 两遍法。

### 别名与对齐

- 每个一次性函数都支持 `out == in`（不变式 I4）。
- 部分重叠是 `AEAD_ERR_OVERLAP`，在第一次写入之前检测。
- AAD 可以与 `in` 重叠（两者都只读），**不得**与 `out` 或 `tag` 重叠；这一
  点被检查。
- `tag` 在解密时必须指向至少 `tag_len` 个可读字节，在加密时至少 `tag_len` 个
  可写字节，且不得与 `out` 重叠。
- key、nonce、AAD、输入、输出、tag 缓冲区**不要求任何对齐**。每个后端对数据
  使用非对齐加载；只有**上下文**需要对齐。

---

## 两密钥上下文 `aead_siv_key`

```c
#define AEAD_SIV_KEY_BYTES  832u
#define AEAD_SIV_KEY_ALIGN  64u

typedef struct aead_siv_key {
    AEAD_ALIGN(AEAD_SIV_KEY_ALIGN) uint8_t opaque[AEAD_SIV_KEY_BYTES];
} aead_siv_key;
```

布局，832 字节，64 对齐：头部 16 | 调度 1（MAC/S2V 密钥）384 | 调度 2
（CTR 密钥）384 | 填充 48。

### `aead_siv_key_init` / `aead_siv_key_init_ex`

```c
aead_status aead_siv_key_init(aead_siv_key *key_ctx, aead_cipher cipher,
                              const uint8_t *key, size_t key_len);
aead_status aead_siv_key_init_ex(aead_siv_key *key_ctx, aead_cipher cipher,
                                 const uint8_t *key, size_t key_len,
                                 aead_backend backend);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `cipher` — `AEAD_CIPHER_AES_128/_192/_256`（SM4 是 `AEAD_ERR_NOT_SUPPORTED`，没有标准化的 SM4-SIV）；`key_len` — 恰好 2 × 密钥大小：32、48 或 64；`key` — `key[0..n-1]` 是 MAC/S2V 密钥，`key[n..2n-1]` 是 CTR 密钥（RFC 5297 2.4、RFC 8452 4） |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`、`AEAD_ERR_KEY_LEN`、`AEAD_ERR_NOT_SUPPORTED`（SM4）、`AEAD_ERR_BACKEND_UNAVAILABLE` |
| 失败时 | 上下文被完全清零 |
| 线程安全 | 每对象安全；不同对象跨线程安全 |
| 常数时间 | 耗时只依赖 cipher 与 key_len |

AES-GCM-SIV 请传 `cipher = AEAD_CIPHER_AES_128`、`key_len = 32`（或
`AES_256` 配 `key_len = 64`）。

### `aead_siv_key_clear`

```c
void aead_siv_key_clear(aead_siv_key *key_ctx);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `key_ctx` — NULL 安全 |
| 返回 | 无 |
| 错误码 | 无 |
| 幂等性 | 对 NULL 安全、两次安全、对全零块安全 |
| 线程安全 | 同 `aead_key_clear` |
| 常数时间 | 是 |

---

## 通用一次性参数结构

```c
typedef struct aead_aead_params {
    aead_mode           mode;
    const aead_key     *key;
    const aead_siv_key *siv_key;
    const uint8_t      *raw_key;
    const uint8_t      *nonce;
    size_t              nonce_len;
    const aead_buf     *ad;
    size_t              ad_count;
    const uint8_t      *in;
    size_t              in_len;
    uint8_t            *out;
    size_t              out_cap;
    uint8_t            *tag;
    size_t              tag_len;
    uint32_t            flags;
} aead_aead_params;
```

| 字段 | 说明 |
| --- | --- |
| `mode` | 任意 `AEAD_MODE_*`（GCM、CCM、EAX、OCB、SIV、GCM-SIV、CHACHA20_POLY1305、XCHACHA20_POLY1305） |
| `key` | 单密钥模式（GCM/CCM/EAX/OCB）；SIV/GCM-SIV 时为 NULL |
| `siv_key` | SIV 与 GCM-SIV；其他模式为 NULL |
| `raw_key` | ChaCha20-Poly1305 / XChaCha20-Poly1305（32 字节）；其他模式为 NULL。**独立字段而不是重载 `key`**，因为 ChaCha20 没有密钥调度 |
| `nonce` | 按上面的 nonce 表；只有在 `nonce_len == 0` 且模式允许（仅 SIV）时才可为 NULL |
| `ad` | 有序 AD 分量。除 SIV 外，每个模式按顺序拼接这些分量。RFC 5297 区分它们，SIV 路径保留该区分 |
| `ad_count` | 无 AAD 时为 0；大于 126 是 `AEAD_ERR_AD_COUNT`（仅 SIV） |
| `in` / `in_len` / `out` / `out_cap` | `out_cap` 必须 ≥ `in_len`，否则 `AEAD_ERR_BUFFER_TOO_SMALL` |
| `tag` | 加密时为输出；解密时为输入。**不得与 `out` 重叠** |
| `tag_len` | 按标签表 |
| `flags` | `AEAD_FLAG_VERIFY_ONLY` 或 0。未知位是 `AEAD_ERR_INVALID_ARG`。在调用期间锁存 |

**本结构里没有 `SIZE_MAX` 哨兵**：每个长度都是普通值，"未知"由流式初始化器
的显式 `len_known` 参数表达。

### `aead_seal`

```c
aead_status aead_seal(const aead_aead_params *params);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `params` — 见上 |
| 返回 | `AEAD_OK`。向 `out` 写 `in_len` 字节，向 `tag` 写 `tag_len` 字节 |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`、`AEAD_ERR_NOT_SUPPORTED`、`AEAD_ERR_BACKEND_UNAVAILABLE`、`AEAD_ERR_KEY_LEN`、`AEAD_ERR_NONCE_LEN`、`AEAD_ERR_TAG_LEN`、`AEAD_ERR_LENGTH_LIMIT`、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_OVERLAP`、`AEAD_ERR_COUNTER_EXHAUSTED`、`AEAD_ERR_AD_COUNT`、`AEAD_ERR_CTX_CORRUPT`、`AEAD_ERR_ABI_MISMATCH` |
| 线程安全 | 是。对密钥上下文只读（不变式 I8） |
| 常数时间 | 是。耗时只依赖长度，不依赖密钥或明文 |

**多 AD 分量的限制**：除 SIV 外的每个模式都把多个分量拼接进一个 1024 字节的
栈缓冲，所以拼接总量超过 1024 字节是 `AEAD_ERR_LENGTH_LIMIT`——另一种选择是
分配内存，不变式 I1 禁止分配。单个分量直接透传，不受此限。SIV 不受此限，
因为它把分量作为分量处理；SIV 改由 `AEAD_SIV_MAX_AD` 限制为最多 126 个分量。

### `aead_open`

```c
aead_status aead_open(const aead_aead_params *params);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | 同上 |
| 返回 | `AEAD_OK` 时 `out` 持有 `in_len` 字节 |
| 错误码 | 同 `aead_seal`，外加 `AEAD_ERR_AUTH_FAILED` |
| 失败时 | 见"失败时的输出缓冲区状态" |
| `AEAD_FLAG_VERIFY_ONLY` | `out` 可为 NULL 且 `out_cap` 为 0；只检查标签。两遍安全解密法的第一遍 |
| 线程安全 | 是 |
| 常数时间 | **是**。标签比较是常数时间（`aead_ct_memcmp`） |

---

## 每算法一次性：统一的 11 参数形状

```c
aead_status <alg>_seal(const <keytype> *key,
                       const uint8_t *nonce, size_t nonce_len,
                       const uint8_t *aad,   size_t aad_len,
                       const uint8_t *in,    size_t in_len,
                       uint8_t *out, size_t out_cap,
                       uint8_t *tag, size_t tag_len);

aead_status <alg>_open(... same, with `const uint8_t *tag` ...);
```

seal 与 open 只在 tag 指针的 const 性上不同，两处机器调用约定相同，
一个 typedef 可以容纳任一者。`aad` 在 `aad_len == 0` 时可为 NULL。
`out_cap` 必须 ≥ `in_len`。

```c
typedef aead_status (*aead_seal_fn)(const aead_key *key,
                                    const uint8_t *nonce, size_t nonce_len,
                                    const uint8_t *aad, size_t aad_len,
                                    const uint8_t *in, size_t in_len,
                                    uint8_t *out, size_t out_cap,
                                    uint8_t *tag, size_t tag_len);

typedef aead_status (*aead_open_fn)(const aead_key *key,
                                    const uint8_t *nonce, size_t nonce_len,
                                    const uint8_t *aad, size_t aad_len,
                                    const uint8_t *in, size_t in_len,
                                    uint8_t *out, size_t out_cap,
                                    const uint8_t *tag, size_t tag_len);
```

### 具体函数

| 函数 | nonce | tag |
| --- | --- | --- |
| `aead_gcm_seal` / `aead_gcm_open` | 1..2^32-1 | 4/8/12..16 |
| `aead_ccm_seal` / `aead_ccm_open` | 7..13 | 4/6/8/10/12/14/16 |
| `aead_eax_seal` / `aead_eax_open` | 1..2^32-1 | 1..16 |
| `aead_ocb_seal` / `aead_ocb_open` | 1..15 | 8..16 |
| `aead_sm4_gcm_seal` / `aead_sm4_gcm_open` | 1..2^32-1 | 4/8/12..16 |
| `aead_sm4_ccm_seal` / `aead_sm4_ccm_open` | 7..13 | 4/6/8/10/12/14/16 |

SM4-GCM 与 SM4-CCM 的密钥必须用 `AEAD_CIPHER_SM4` 初始化，否则
`AEAD_ERR_STATE`。

所有函数的参数、返回、错误码与线程安全性质与 `aead_seal`/`aead_open` 一致；
SM4 变体多一个 `AEAD_ERR_STATE`（密钥 cipher 不匹配）。

---

## AES-SIV（RFC 5297）

```c
#define AEAD_SIV_MAX_AD  126u
```

SIV 是**确定性**的：标签是 (AD..., 明文) 的函数，所以 nonce 重用只对**相同
消息**降低机密性，**永不**影响真实性。原因在于当 nonce 唯一性无法保证时，
SIV 是推荐的构造（RFC 5297 1.3.2）。

最多 126 个 AD 分量（RFC 5297 2.6）；更多是 `AEAD_ERR_AD_COUNT`。`tag_len`
必须是 16（否则 `AEAD_ERR_TAG_LEN`）。`nonce_len` 可以为 0。

### `aead_siv_seal` / `aead_siv_open`

```c
aead_status aead_siv_seal(const aead_siv_key *key,
                          const uint8_t *nonce, size_t nonce_len,
                          const uint8_t *aad, size_t aad_len,
                          const uint8_t *in, size_t in_len,
                          uint8_t *out, size_t out_cap,
                          uint8_t *tag, size_t tag_len);
aead_status aead_siv_open(const aead_siv_key *key,
                          const uint8_t *nonce, size_t nonce_len,
                          const uint8_t *aad, size_t aad_len,
                          const uint8_t *in, size_t in_len,
                          uint8_t *out, size_t out_cap,
                          const uint8_t *tag, size_t tag_len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `nonce` — 被当作最后一个 AD 分量；可为 NULL 且 `nonce_len == 0`；`aad` — 单个连续 AAD 分量 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_TAG_LEN`（非 16）、`AEAD_ERR_LENGTH_LIMIT`、`AEAD_ERR_OVERLAP`、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_CTX_CORRUPT`、`AEAD_ERR_NOT_SUPPORTED`（SM4 密钥） |
| 线程安全 | 是 |
| 常数时间 | 是 |

**历史缺陷（已修复）**：早期 `siv_open_impl()` 按 `uint8_t chunk[256]` 分块解密，
且**每个分块都从 V 重新开始 CTR 计数器**，导致明文长度 > 256 字节时解密失败并
返回 `AEAD_ERR_AUTH_FAILED`。现在 `src/aead/aead_siv.c` 跨分块保持同一个计数器
（`siv_ctr_stream()`），因此 `aead_siv_open()` 可接受直到 `AEAD_SIV_MAX_BYTES`
的所有长度。该回归由 `tests/cxx/test_cxx_wrapper.cpp` 中的
`cxx_siv_long_message_roundtrip` 固定，它在原 256 字节边界两侧做往返测试。

### `aead_siv_seal_ad` / `aead_siv_open_ad`

```c
aead_status aead_siv_seal_ad(const aead_siv_key *key,
                             const aead_buf *ad, size_t ad_count,
                             const uint8_t *in, size_t in_len,
                             uint8_t *out, size_t out_cap,
                             uint8_t *tag, size_t tag_len);
aead_status aead_siv_open_ad(const aead_siv_key *key,
                             const aead_buf *ad, size_t ad_count,
                             const uint8_t *in, size_t in_len,
                             uint8_t *out, size_t out_cap,
                             const uint8_t *tag, size_t tag_len);
```

完整的 RFC 5297 形式：`ad[0..ad_count-1]` 是按顺序的 AD 分量。**这是使用
SIV 多分量的唯一途径**（11 参数形式只有一个连续 AAD）。

| 项目 | 说明 |
| --- | --- |
| 错误码 | 同上，外加 `AEAD_ERR_AD_COUNT`（> 126） |
| 线程安全 | 是 |
| 常数时间 | 是 |

---

## AES-GCM-SIV（RFC 8452）

```c
#define AEAD_GCM_SIV_NONCE_BYTES    12u
#define AEAD_GCM_SIV_TAG_BYTES      16u
#define AEAD_GCM_SIV_MAX_BYTES      (((uint64_t)1) << 36)
```

nonce 恰好 12 字节；tag 恰好 16。明文与 AAD **各自**限制在 2^36 字节
（RFC 8452 第 4 节），并且**分别**检查：只检查其一的实现会让另一者越界，之后
安全证明不再成立。

### `aead_gcm_siv_seal` / `aead_gcm_siv_open`

签名与 `aead_siv_seal`/`aead_siv_open` 相同（用 `aead_siv_key`）。额外错误码
`AEAD_ERR_NONCE_LEN`（非 12）。线程安全，常数时间。

---

## ChaCha20-Poly1305 与 XChaCha20-Poly1305（RFC 8439）

```c
aead_status aead_chacha20_poly1305_seal(
    const uint8_t key[AEAD_CHACHA20_KEY_SIZE],
    const uint8_t *nonce, size_t nonce_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *in, size_t in_len,
    uint8_t *out, size_t out_cap,
    uint8_t *tag, size_t tag_len);

aead_status aead_chacha20_poly1305_open(
    const uint8_t key[AEAD_CHACHA20_KEY_SIZE],
    const uint8_t *nonce, size_t nonce_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *in, size_t in_len,
    uint8_t *out, size_t out_cap,
    const uint8_t *tag, size_t tag_len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `key` — 原始 32 字节值，**不是** `aead_key`，因为 ChaCha20 没有密钥调度；`nonce` — 12（ChaCha20）或 24（XChaCha20）字节，长度选择变体；`tag_len` — 必须为 16 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_NONCE_LEN`（非 12/24）、`AEAD_ERR_TAG_LEN`（非 16）、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_OVERLAP`、`AEAD_ERR_AUTH_FAILED` |
| 就地 | 支持 `out == in` |
| 线程安全 | 是 |
| 常数时间 | 是 |

**性能说明（当前状态）**：本函数走融合的 ChaCha20-Poly1305 路径，约 0.49 cpb。
独立的 `aead_chacha20_*` API 走另一条纯软件路径，约 5.7 cpb。两者不可互相
替代；差距正在修复中。

---

## 流式 AEAD 上下文

### 上下文大小与布局

| 模式 | 大小 | 布局 |
| --- | --- | --- |
| GCM | 512 | hdr 16 \| key 384 \| H 16 \| J0 16 \| E(K,J0) 16 \| Y 16 \| aad_len 8 \| msg_len 8 \| tag_len 4 \| dir_phase 4 \| pad 24 |
| CCM | 512 | hdr 16 \| key 384 \| B0 16 \| CTR 16 \| MAC 16 \| buf 16 \| buflen 4 \| tag_len 4 \| L 4 \| msg_len 8 \| processed 8 \| dir_phase 4 \| pad 16 |
| EAX | 576 | hdr 16 \| key 384 \| nonce_mac 16 \| hdr_mac 16 \| msg_mac 16 \| ctr 16 \| omac 16 \| buf 16 \| buflen 4 \| tag_len 4 \| dir_phase 4 \| pad 64 |
| OCB | 576 | hdr 16 \| key 384 \| L_0 16 \| L_* 16 \| L_$ 16 \| Offset 16 \| Checksum 16 \| buf 16 \| buflen 4 \| tag_len 4 \| dir_phase 4 \| blocks 8 \| pad 64 |
| CCP | 256 | hdr 16 \| key 32 \| nonce 12 \| poly_key 32 \| r 24 \| h 24 \| pad 16 \| buflen 4 \| buf 16 \| counter 4 \| tag_len 4 \| dir_phase 4 \| aad_len 8 \| msg_len 8 \| consumed 8 \| pad 40 |

`dir_phase` 把方向放在低 16 位、阶段放在高 16 位，所以一个字同时承载两者，
并且每个上下文都落在 64 字节边界上。

**每个流式上下文都复制密钥调度**，所以调用方可以在 init 之后立即清除源
`aead_key`，密钥清零不影响流。

```c
#define AEAD_GCM_STREAM_BYTES       512u
#define AEAD_CCM_STREAM_BYTES       512u
#define AEAD_EAX_STREAM_BYTES       576u
#define AEAD_OCB_STREAM_BYTES       576u
#define AEAD_CCP_STREAM_BYTES       256u
#define AEAD_ANY_STREAM_BYTES       576u
#define AEAD_STREAM_ALIGN           64u
```

### 通用流式（运行时模式）

```c
aead_status aead_any_stream_init(aead_any_stream *st, aead_mode mode,
                                 const aead_key *key,
                                 const uint8_t *nonce, size_t nonce_len,
                                 size_t aad_len, int aad_len_known,
                                 size_t msg_len, int msg_len_known,
                                 size_t tag_len);
aead_status aead_any_stream_init_decrypt(aead_any_stream *st, aead_mode mode,
                                         const aead_key *key,
                                         const uint8_t *nonce, size_t nonce_len,
                                         size_t aad_len, int aad_len_known,
                                         size_t msg_len, int msg_len_known,
                                         size_t tag_len);
aead_status aead_any_stream_aad(aead_any_stream *st,
                                const uint8_t *aad, size_t len);
aead_status aead_any_stream_update(aead_any_stream *st,
                                   const uint8_t *in, size_t len,
                                   uint8_t *out, size_t out_cap,
                                   size_t *out_len);
aead_status aead_any_stream_final_encrypt(aead_any_stream *st,
                                          uint8_t *out, size_t out_cap,
                                          size_t *out_len,
                                          uint8_t *tag, size_t tag_len);
aead_status aead_any_stream_final_decrypt(aead_any_stream *st,
                                          uint8_t *out, size_t out_cap,
                                          size_t *out_len,
                                          const uint8_t *tag, size_t tag_len);
void aead_any_stream_clear(aead_any_stream *st);
aead_mode aead_any_stream_mode(const aead_any_stream *st);
```

| 项目 | 说明 |
| --- | --- |
| 支持的模式 | 仅 GCM、CCM、EAX、OCB。**SIV/GCM-SIV 是 `AEAD_ERR_NOT_SUPPORTED`**，ChaCha20-Poly1305 请用其专用函数 |
| `st` | 可以是 `aead_any_stream` 或任何每模式流式上下文（它们共享相同的对齐，且 union 最大）。传一个更小的上下文是 `AEAD_ERR_BUFFER_TOO_SMALL` |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`、`AEAD_ERR_NONCE_LEN`、`AEAD_ERR_TAG_LEN`、`AEAD_ERR_KEY_LEN`、`AEAD_ERR_STATE`、`AEAD_ERR_LENGTH_LIMIT`、`AEAD_ERR_NOT_SUPPORTED`、`AEAD_ERR_BACKEND_UNAVAILABLE` |
| init 失败时 | 上下文被清零 |
| 线程安全 | 每对象安全；不同对象跨线程安全 |
| 常数时间 | 是 |

**每模式函数仍是推荐路径**：它们与正确的上下文类型做类型检查，无法用错误的
模式调用。

### 每模式流式初始化

方向在**名字里**，从不是布尔值或枚举参数：`AEAD_ENCRYPT` 是 0、`AEAD_DECRYPT`
是 1，所以参数转置会静默地把加密器变成解密器。

```c
/* GCM / EAX / OCB: 8 参数 + tag_len */
aead_status aead_gcm_stream_init(aead_gcm_stream *st,
                                 const aead_key *key,
                                 const uint8_t *nonce, size_t nonce_len,
                                 size_t aad_len, int aad_len_known,
                                 size_t msg_len, int msg_len_known,
                                 size_t tag_len);
aead_status aead_gcm_stream_init_decrypt(...);
aead_status aead_eax_stream_init(aead_eax_stream *st,
                                 const aead_key *key,
                                 const uint8_t *nonce, size_t nonce_len,
                                 size_t aad_len, int aad_len_known,
                                 size_t msg_len, int msg_len_known,
                                 size_t tag_len);
aead_status aead_eax_stream_init_decrypt(...);
aead_status aead_ocb_stream_init(aead_ocb_stream *st,
                                 const aead_key *key,
                                 const uint8_t *nonce, size_t nonce_len,
                                 size_t aad_len, int aad_len_known,
                                 size_t msg_len, int msg_len_known,
                                 size_t tag_len);
aead_status aead_ocb_stream_init_decrypt(...);

/* CCM: 长度必须已知，所以没有 *_known 标志 */
aead_status aead_ccm_stream_init(aead_ccm_stream *st,
                                 const aead_key *key,
                                 const uint8_t *nonce, size_t nonce_len,
                                 size_t aad_len, size_t msg_len,
                                 size_t tag_len);
aead_status aead_ccm_stream_init_decrypt(...);

/* ChaCha20-Poly1305 / XChaCha20-Poly1305: 原始密钥，无 tag_len */
aead_status aead_chacha20_poly1305_stream_init(
        aead_ccp_stream *st,
        const uint8_t key[AEAD_CHACHA20_KEY_SIZE],
        const uint8_t *nonce, size_t nonce_len,
        size_t aad_len, int aad_len_known,
        size_t msg_len, int msg_len_known);
aead_status aead_chacha20_poly1305_stream_init_decrypt(...);
```

| 项目 | 说明 |
| --- | --- |
| `aad_len` / `msg_len` | 是**总长度**。事先不知道时传 `len_known = 0` 和值 0；实现随后无法预检算法长度上限，而会在越界发生时检测到（`AEAD_ERR_LENGTH_LIMIT`） |
| `aad_len_known` / `msg_len_known` | **`int`，不是 `size_t`**。CCM 与 GCM-SIV **要求**长度事先给出（它们的第一个 MAC 块编码了长度），所以对它们 `len_known` 必须为 1，否则 `AEAD_ERR_INVALID_ARG` |
| 返回 | `AEAD_OK` |
| 错误码 | 同 `aead_any_stream_init` |
| init 失败时 | 上下文被清零 |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

**ChaCha20-Poly1305 的 `nonce_len` 参数**：12 选择 ChaCha20-Poly1305，24 选择
XChaCha20-Poly1305。标签长度由构造固定为 16，所以不是参数。

### `*_stream_aad`

```c
aead_status aead_gcm_stream_aad(aead_gcm_stream *st,
                                const uint8_t *aad, size_t len);
/* 同样形式：ccm / eax / ocb / chacha20_poly1305 */
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `aad` — 任意分片，长度含 0 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_STATE`（数据之后再加 AAD） |
| 调用顺序 | 第一次 `update()` 之前任意多次 |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

数据之后加 AAD 是 `AEAD_ERR_STATE`，因为 GCM 的标签在密文之前覆盖 AAD，接受
迟到的 AAD 将需要缓冲整条消息。

### `*_stream_update`

```c
aead_status aead_gcm_stream_update(aead_gcm_stream *st,
                                   const uint8_t *in, size_t len,
                                   uint8_t *out, size_t out_cap,
                                   size_t *out_len);
/* 同样形式：ccm / eax / ocb / chacha20_poly1305 */
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `len` — 任意分片长度，含 0 和非 16 倍数；`out_cap` — 必须 ≥ `len`；`out_len` — 输出，`*out_len <= len` 且可能为 0 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_OVERLAP`、`AEAD_ERR_STATE`、`AEAD_ERR_COUNTER_EXHAUSTED`、`AEAD_ERR_LENGTH_LIMIT` |
| `*out_len` 规则 | GCM、CCM、EAX、ChaCha20-Poly1305：每次调用 `*out_len == len`。**OCB：`*out_len` 可能比 `len` 少最多 15**，因为最后的明文残块使用 `Offset_*`，而它只有在消息结束时才确定。余量由 final 调用输出 |
| 就地 | `in == out` 支持；部分重叠是 `AEAD_ERR_OVERLAP` |
| `update(0)` | 纯空操作，**不**离开 AAD 阶段（不变式 I7） |
| 解密 | 输出的字节是**暂定的**。在 final 返回 `AEAD_OK` 之前调用方不得采信 |
| 错误影响 | `NULL_PTR`、`BUFFER_TOO_SMALL`、`OVERLAP` 之后上下文仍可用，可重试；`STATE`、`COUNTER_EXHAUSTED`、`LENGTH_LIMIT` 之后上下文进入失败状态，直到被清除前每次调用都返回 `AEAD_ERR_STATE` |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

**调用方永远不得假定 `*out_len == len`。**

### `*_stream_final_encrypt` / `*_stream_final_decrypt`

```c
aead_status aead_gcm_stream_final_encrypt(aead_gcm_stream *st,
                                          uint8_t *out, size_t out_cap,
                                          size_t *out_len,
                                          uint8_t *tag, size_t tag_len);
aead_status aead_gcm_stream_final_decrypt(aead_gcm_stream *st,
                                          uint8_t *out, size_t out_cap,
                                          size_t *out_len,
                                          const uint8_t *tag, size_t tag_len);
/* 同样形式：ccm / eax / ocb / chacha20_poly1305 */
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `out_len` — 输出 0..15 个尾随字节（仅 OCB） |
| 加密 | `tag` 是 `tag_len` 字节的输出缓冲区 |
| 解密 | `tag` 是收到的标签；不匹配时**本次调用写入的尾随字节被清零**并返回 `AEAD_ERR_AUTH_FAILED` |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_STATE`、`AEAD_ERR_TAG_LEN`、`AEAD_ERR_AUTH_FAILED` |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `*_stream_clear`

```c
void aead_gcm_stream_clear(aead_gcm_stream *st);
/* 同样形式：ccm / eax / ocb / chacha20_poly1305 / any */
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `st` — NULL 安全 |
| 返回 | 无 |
| 错误码 | 无 |
| 幂等性 | 对 NULL 安全、两次安全、对全零块安全 |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

---

## 上限与自省

| 宏 | 值 | 含义 |
| --- | --- | --- |
| `AEAD_GCM_MAX_BLOCKS` | `2^32 - 2` | GCM 最大分组数 |
| `AEAD_GCM_MAX_BYTES` | `2^36 - 32` | GCM 最大字节数（2^39 - 256 位） |
| `AEAD_OCB_MAX_BLOCKS` | `~0` | OCB 每消息硬上限（长度编码是 64 位） |
| `AEAD_OCB_KEY_BLOCK_BUDGET` | `2^48 - 1` | OCB 每密钥预算（4 PiB），使 s²/2^128 优势保持很小。**这是调用方拥有的使用预算**，因为库不追踪每密钥用量 |
| `AEAD_OCB_MAX_NONCE_BYTES` | 15 | OCB nonce 上限 |
| `AEAD_SIV_MAX_BYTES` | `2^36 - 16` | SIV 消息上限（RFC 5297 2.6） |
| `AEAD_CCM_MAX_BYTES` | `~0` | CCM 消息上限（依赖 L） |
| `AEAD_CCM_MAX_BYTES_FOR_L(L)` | — | 给定 L 的 CCM 上限 |
| `AEAD_CCP_MAX_BYTES` | `2^38 - 64` | ChaCha20-Poly1305 上限 |

**OCB 有两个不同的上限**（RFC 7253 第 5 节，不是第 4.1 节）：每**消息**永不
接近或超过 2^64 分组（硬上限）；每**密钥**最多 2^48 分组（4 PiB），使
s²/2^128 优势保持很小。混淆两者必然在某个方向上产生缺陷。

### `aead_tag_len_valid`

```c
int aead_tag_len_valid(aead_mode mode, size_t tag_len);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | `tag_len` 对该模式结构上允许时返回 1 |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 是 |

### `aead_tag_len_safe`

```c
int aead_tag_len_safe(aead_mode mode, size_t tag_len);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | `tag_len` 满足本库安全建议时返回 1：≥ 12 字节，或固定标签模式的完整长度 |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 是 |

较短的标签对 GCM/CCM/EAX/OCB 结构上合法，但带有 SP 800-38D 第 8.3 节的义务。
**这是与 `aead_tag_len_valid()` 分开的调用，以便这个区分不会被忽略。**

### `aead_nonce_len_valid`

```c
int aead_nonce_len_valid(aead_mode mode, size_t nonce_len);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | `nonce_len` 对该模式允许时返回 1 |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 是 |

### `aead_mode_is_aead`

```c
int aead_mode_is_aead(aead_mode mode);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | `mode` 在本构建中是 AEAD 构造时返回 1 |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 是 |

### `aead_ciphertext_overhead`

```c
size_t aead_ciphertext_overhead(aead_mode mode, size_t tag_len);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | 密文开销（即标签）字节数；模式非 AEAD 或标签长度无效时返回 0 |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 是 |

### `aead_max_message_bytes`

```c
uint64_t aead_max_message_bytes(aead_mode mode);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | 该模式单条消息接受的最大明文字节数；非 AEAD 模式返回 0 |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 是 |

---

## 另见

- [guide/streaming.zh.md](../guide/streaming.zh.md) — 分片规则与 OCB 的延迟输出
- [guide/security.zh.md](../guide/security.zh.md) — 失败语义与两遍解密法
- [`aead_common.h`](aead_common.zh.md) — 状态码与密钥上下文
