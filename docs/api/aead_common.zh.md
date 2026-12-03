# `aead_common.h` — 核心类型、状态码、密钥上下文

[English](aead_common.en.md) | 简体中文

---

## 概述

本头文件定义了库的**契约基础**：状态码、标志位、身份枚举、密钥上下文
（`aead_key`）、字节区间（`aead_buf`）、内存辅助函数与上下文自省函数。

**它不依赖任何其他公共头文件**（`aead_common.h` 位于包含图根部）。任何其他
公共头都可以单独包含。

### 设计不变式

以下 10 条不变式是**可测试的契约**，不是实现细节：

| 编号 | 内容 |
| --- | --- |
| I1 | 密码学核心不分配内存。每个上下文都是固定的公开大小。可选传输层（`src/net`，由 `AEAD_BUILD_ASIO` 启用，不属于这些头文件）会分配其 reactor 对象，不在本不变式范围内。 |
| I2 | 公共上下文内部**不含指针**；上下文可以 `memcpy` 到新地址后继续使用。 |
| I3 | 上下文大小在 ILP32、LP64、LLP64 上完全一致。 |
| I4 | 不使用 `restrict`；支持精确就地（`out == in`）；部分重叠是 `AEAD_ERR_OVERLAP`。 |
| I5 | 每个失败都是独立的负 `aead_status`。无 `errno`、无错误队列、无 `abort`、无 `exit`。 |
| I6 | 标志在 init 时锁存，**永不改变密文、标签或密钥流**；只影响错误路径行为。 |
| I7 | `update(len == 0)` 是纯空操作：不推进阶段。 |
| I8 | 一次性操作对密钥上下文**只读**，因此一个密钥上下文可被任意多线程共享。 |
| I9 | 一次性解密返回 `AEAD_ERR_AUTH_FAILED` 时，会清零调用方的**整个** out 缓冲区。 |
| I10 | 不检测弱密钥或 nonce 重用；两者都是调用方的责任，头文件明示如此。 |

---

## 状态码 `aead_status`

`AEAD_OK` 为 0，所有错误为互不相同的负值。因此 `st != AEAD_OK` 与 `st < 0`
等价。数值在整个 1.x ABI 内冻结，只允许追加。

| 值 | 名称 | 含义 |
| --- | --- | --- |
| 0 | `AEAD_OK` | 成功 |
| -1 | `AEAD_ERR_INVALID_ARG` | 参数值超出范围 |
| -2 | `AEAD_ERR_NULL_PTR` | 必需指针为 NULL |
| -3 | `AEAD_ERR_BUFFER_TOO_SMALL` | `out_cap` / `tag_cap` 不足 |
| -4 | `AEAD_ERR_STATE` | 调用顺序错误或方向错误 |
| -5 | `AEAD_ERR_OVERLAP` | 非法的部分重叠 |
| -6 | `AEAD_ERR_NOT_SUPPORTED` | 未编入本构建，或本构建不提供 |
| -7 | `AEAD_ERR_BACKEND_UNAVAILABLE` | 强制指定的后端在本 CPU 上不可用 |
| -8 | `AEAD_ERR_KEY_LEN` | 密钥长度对该密码无效 |
| -9 | `AEAD_ERR_NONCE_LEN` | nonce 长度对该模式无效 |
| -10 | `AEAD_ERR_TAG_LEN` | 标签长度对该模式无效 |
| -11 | `AEAD_ERR_LENGTH_LIMIT` | 消息或 AAD 超出算法上限 |
| -12 | `AEAD_ERR_INCOMPLETE_BLOCK` | `final()` 时存在残余分组 |
| -13 | `AEAD_ERR_DATA_UNIT_LEN` | XTS 数据单元 < 16 B 或 > 16 MiB |
| -14 | `AEAD_ERR_COUNTER_EXHAUSTED` | 密钥流计数器域已用尽 |
| -15 | `AEAD_ERR_AUTH_FAILED` | 标签或填充不匹配；**out 已被清零** |
| -16 | `AEAD_ERR_INTERNAL` | 不变式被破坏；请报告缺陷 |
| -17 | `AEAD_ERR_CTX_CORRUPT` | 上下文 magic/kind 不匹配 |
| -18 | `AEAD_ERR_ABI_MISMATCH` | 上下文 ABI 版本不同 |
| -19 | `AEAD_ERR_AD_COUNT` | SIV 的 AD 分量超过 126 个 |

**注意 `AEAD_ERR_AUTH_FAILED` 与 `AEAD_ERR_CTX_CORRUPT` 的区别**：前者是
"数据不可信但结构合法"，后者是"上下文本身不是一个有效上下文"。把前者误判为
后者会把伪造接受变成内部错误，反之亦然。

### `aead_status_str`

```c
const char *aead_status_str(aead_status status);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `status` — 任意 `aead_status` 值，包括越界值 |
| 返回 | **永不为 NULL**。已知值为稳定的英文描述；未知值返回 `"unknown status"` |
| 错误码 | 无（不返回状态） |
| 线程安全 | 是。返回静态存储，永不释放 |
| 常数时间 | 不适用（只用于诊断输出） |

---

## 操作标志

标志在 init 时验证、锁存在上下文头部，之后永不改变（不变式 I6）。

| 值 | 名称 | 作用 |
| --- | --- | --- |
| `0x00000000` | `AEAD_FLAG_NONE` | 无标志 |
| `0x00000001` | `AEAD_FLAG_NO_PADDING` | ECB/CBC：不添加也不移除 PKCS#7 填充 |
| `0x00000002` | `AEAD_FLAG_CTR_LOW32` | CTR：只递增低 32 位，回绕时报错 |
| `0x00000010` | `AEAD_FLAG_VERIFY_ONLY` | 一次性解密：只验证标签，不产出明文 |
| `0x00000020` | `AEAD_FLAG_ALLOW_COUNTER_OVERFLOW` | 仅测试钩子；默认构建中为 `AEAD_ERR_INVALID_ARG` |

`AEAD_FLAG_ALL_MASK` 为 `0x33`。未知位是 `AEAD_ERR_INVALID_ARG`。

---

## 身份枚举

### `aead_dir`

`AEAD_ENCRYPT = 0`、`AEAD_DECRYPT = 1`。

**注意**：0 是加密，所以一个参数转置会把加密器静默变成解密器。这就是为什么
每个流式 init 都有**方向在名字里**的版本（`*_init_encrypt` /
`*_init_decrypt`），推荐使用后者。

### `aead_cipher`

| 值 | 名称 |
| --- | --- |
| 0 | `AEAD_CIPHER_NONE` |
| 1 | `AEAD_CIPHER_AES_128` |
| 2 | `AEAD_CIPHER_AES_192` |
| 3 | `AEAD_CIPHER_AES_256` |
| 4 | `AEAD_CIPHER_SM4` |
| 5 | `AEAD_CIPHER_CHACHA20` |
| 6 | `AEAD_CIPHER_COUNT`（哨兵，非有效值） |

### `aead_mode`

`NONE`、`ECB`、`CBC`、`CFB128`、`OFB`、`CTR`、`XTS`、`CMAC`、`GCM`、`CCM`、
`EAX`、`OCB`、`SIV`、`GCM_SIV`、`CHACHA20_POLY1305`、
`XCHACHA20_POLY1305`，哨兵为 `AEAD_MODE_COUNT`。

`AEAD_MODE_COUNT` 永远不是有效模式。`aead_alg_get()` 枚举的是本构建**实际
提供**的 (cipher, mode) 组合。

### `aead_backend`

| 值 | 名称 | 说明 |
| --- | --- | --- |
| 0 | `AEAD_BACKEND_AUTO` | **只是请求值**；上下文总是锁存具体 id |
| 1 | `AEAD_BACKEND_SOFT` | 便携 C99，总是可用 |
| 2 | `AEAD_BACKEND_AESNI` | x86-64：AES-NI + PCLMUL + SSE4.1 |
| 3 | `AEAD_BACKEND_AVX2` | x86-64：+ AVX2 |
| 4 | `AEAD_BACKEND_VAES` | x86-64：+ VAES + VPCLMUL |
| 5 | `AEAD_BACKEND_AVX512` | x86-64：+ AVX-512F/VL/BW |
| 6 | `AEAD_BACKEND_GFNI` | x86-64：+ GFNI |
| 7 | `AEAD_BACKEND_NEON` | AArch64：crypto 扩展 + NEON |
| 8 | `AEAD_BACKEND_COUNT` | 哨兵 |

### `aead_ctx_kind`

用于诊断与头部 kind 校验：`FREE`、`KEY`、`SIV_KEY`、`STREAM`、`XTS`、
`CMAC`、`GHASH`、`POLYVAL`、`CHACHA20`、`POLY1305`、`SHA256`、
`HMAC_SHA256`、`HKDF_SHA256`、`GCM_STREAM`、`CCM_STREAM`、`EAX_STREAM`、
`OCB_STREAM`、`CCP_STREAM`、`ANY_STREAM`、`COUNT`。

### `aead_state`

`FREE`、`READY`、`AAD`、`DATA`、`FINAL`。

---

## 密钥上下文 `aead_key`

```c
#define AEAD_KEY_BYTES  384u
#define AEAD_KEY_ALIGN  64u

typedef struct aead_key {
    AEAD_ALIGN(AEAD_KEY_ALIGN) uint8_t opaque[AEAD_KEY_BYTES];
} aead_key;
```

一个密钥上下文服务同一密码的**所有模式**与**所有 AEAD 构造**。它 64 字节对齐。

**布局（384 字节 = 6 × 64）：**

| 偏移 | 大小 | 字段 |
| --- | --- | --- |
| 0 | 16 | 头部（magic、abi、kind、phase、flags、cipher、backend、rounds、key_len） |
| 16 | 240 | AES 轮密钥，15 × 16（SM4 使用前 128 字节） |
| 256 | 16 | GCM / SM4-GCM 哈希子密钥 `H = E(K, 0^128)` |
| 272 | 16 | OCB `L_* = dbl(E(K, 0^128))` |
| 288 | 16 | OCB `L_$ = dbl(L_*)` |
| 304 | 16 | CMAC K1 |
| 320 | 16 | CMAC K2 |
| 336 | 48 | 保留 / 尾部填充 |

**每个密钥的模式常数（H、L_*、L_$、K1、K2）都在 init 时立即计算，绝不惰性
计算。** 这正是 `const aead_key *` 真正不可变、因而可跨线程共享的原因。

**没有 960 字节的 AVX-512 预广播缓存。** 15 个广播轮密钥放进 32 个 ZMM 寄存器
中的 15 个，与 8 个数据寄存器和 4 个记账寄存器共存（32 个中的 27 个），所以
AVX-512 内核每次内核调用广播一次。对 1 MiB 消息，这是 15 次广播而不是
229 376 次，并且在**每个**密钥上下文上省下 960 字节——包括从不使用 AES 的
SM4 与 ChaCha20 情形。

### `aead_cipher_key_len_ok`

```c
int aead_cipher_key_len_ok(aead_cipher cipher, size_t key_len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `cipher` — 密码 id；`key_len` — 待检查的字节数 |
| 返回 | `key_len` 对该密码有效时返回 1，否则 0 |
| 错误码 | 无（返回布尔值，不返回状态） |
| 线程安全 | 是（纯函数） |
| 常数时间 | 是（长度不是秘密） |

### `aead_cipher_block_size`

```c
size_t aead_cipher_block_size(aead_cipher cipher);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | AES/SM4 为 16，ChaCha20 为 64；`AEAD_CIPHER_NONE` 或越界值为 0 |
| 错误码 | 无。**永不返回负值，永不故障** |
| 线程安全 | 是 |
| 常数时间 | 是 |

### `aead_cipher_key_size`

```c
size_t aead_cipher_key_size(aead_cipher cipher);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | AES-128/192/256 为 16/24/32，SM4 为 16，ChaCha20 为 32；其他为 0 |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 是 |

**这是"应当生成"的长度**，不只是"碰巧能通过 `aead_cipher_key_len_ok()`"
的长度。

### `aead_cipher_name`

```c
const char *aead_cipher_name(aead_cipher cipher);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | **永不为 NULL**：`"AES-128"`、`"AES-192"`、`"AES-256"`、`"SM4"`、`"ChaCha20"`、`"none"`、`"unknown"` |
| 错误码 | 无 |
| 线程安全 | 是。静态存储，永不释放 |
| 常数时间 | 不适用 |

### `aead_key_init` / `aead_key_init_ex`

```c
aead_status aead_key_init(aead_key *key_ctx, aead_cipher cipher,
                          const uint8_t *key, size_t key_len);
aead_status aead_key_init_ex(aead_key *key_ctx, aead_cipher cipher,
                             const uint8_t *key, size_t key_len,
                             aead_backend backend);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `key_ctx` — 调用方存储，≥ 384 字节，64 字节对齐，内容被忽略；`cipher` — 密码 id；`key` — 密钥字节；`key_len` — 密钥字节数；`backend` — 显式后端，允许 `AEAD_BACKEND_AUTO` |
| 返回 | `AEAD_OK` 或下列错误 |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`（cipher 越界，或 `AEAD_CIPHER_CHACHA20`——它没有密钥调度）、`AEAD_ERR_KEY_LEN`、`AEAD_ERR_NOT_SUPPORTED`（该密码未编入）、`AEAD_ERR_BACKEND_UNAVAILABLE` |
| 失败时 | 上下文被**完全清零** |
| 线程安全 | 每个上下文对象单独使用是安全的；不同对象在不同线程上安全 |
| 常数时间 | 密钥扩展的耗时只依赖 `cipher` 与 `key_len`，不依赖密钥字节 |

`aead_key_init()` 等价于 `aead_key_init_ex(..., AEAD_BACKEND_AUTO)`。

### `aead_key_clear`

```c
void aead_key_clear(aead_key *key_ctx);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `key_ctx` — 可安全为 NULL |
| 返回 | 无 |
| 错误码 | 无 |
| 幂等性 | 对 NULL 安全、调用两次安全、对全零块安全 |
| 线程安全 | 与其他操作同一对象**并发不安全**；不同对象安全 |
| 常数时间 | 是（`aead_secure_zero` 使用 volatile 存储） |

### `aead_key_cipher` / `aead_key_backend` / `aead_key_rounds`

```c
aead_cipher  aead_key_cipher(const aead_key *key_ctx);
aead_backend aead_key_backend(const aead_key *key_ctx);
unsigned     aead_key_rounds(const aead_key *key_ctx);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | `cipher`：init 时锁存的密码，未初始化上下文为 `AEAD_CIPHER_NONE`；`backend`：init 时锁存的后端，未初始化为 `AEAD_BACKEND_AUTO`；`rounds`：AES 轮数 10/12/14，非 AES 或未初始化为 0 |
| 错误码 | 无 |
| 线程安全 | 是（只读） |
| 常数时间 | 是 |

---

## 字节区间 `aead_buf`

```c
typedef struct aead_buf {
    const uint8_t *ptr;
    size_t         len;
} aead_buf;
```

非拥有（指针、长度）对。`ptr` 只有在 `len` 为零时才可为 NULL。用于 SIV 的
有序 AD 分量以及通用 AEAD 参数结构。

---

## 内存辅助函数

### `aead_secure_zero`

```c
void aead_secure_zero(void *ptr, size_t len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `ptr` — 待清零缓冲区；`len` — 字节数 |
| 返回 | 无 |
| 错误码 | 无。`NULL` + `0` 是空操作 |
| 线程安全 | 由调用方保证（不同缓冲区安全） |
| 常数时间 | 使用 volatile 存储，优化器**无法**消除 |

### `aead_ct_memcmp`

```c
int aead_ct_memcmp(const void *a, const void *b, size_t len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `a`、`b` — 待比较缓冲区；`len` — 字节数 |
| 返回 | **memcmp 极性**：相等返回 0，不等返回 1 |
| 错误码 | 无 |
| 线程安全 | 是（只读） |
| 常数时间 | **是**。运行时间只依赖 `len`，与内容无关 |

**极性警告**：返回 0 表示"相等"。这与 `memcmp` 一致，与"返回 0 表示失败"
的常见宏约定相反。一个机械地把 `memcmp` 替换成本函数的改动因此是安全的；
反过来（若极性相反）则会把伪造接受。

### `aead_memxor`

```c
void aead_memxor(uint8_t *dst, const uint8_t *src, size_t len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `dst` — 被 XOR 的目标；`src` — 源；`len` — 字节数 |
| 返回 | 无。执行 `dst ^= src` |
| 错误码 | 无。`dst` 与 `src` **不得重叠** |
| 线程安全 | 由调用方保证 |
| 常数时间 | 是 |

### `aead_ranges_overlap`

```c
int aead_ranges_overlap(const void *p, size_t len,
                        const void *q, size_t len2);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | `[p, p+len)` 与 `[q, q+len2)` 部分重叠时返回 1；**精确相等也返回 1** |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 是（只比较地址与长度） |

---

## 上下文自省（诊断用；正确使用从不需要）

### `aead_ctx_bytes` / `aead_ctx_align`

```c
size_t aead_ctx_bytes(aead_ctx_kind kind);
size_t aead_ctx_align(aead_ctx_kind kind);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | 该 kind 的运行时大小 / 对齐要求；未知 kind 返回 0 |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 是 |

### `aead_ctx_kind_of` / `aead_ctx_state`

```c
aead_ctx_kind aead_ctx_kind_of(const void *ctx);
aead_state    aead_ctx_state(const void *ctx);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | 上下文记录的 kind / phase；无效上下文返回 `AEAD_CTX_KIND_FREE` / `AEAD_STATE_FREE` |
| 错误码 | 无。**永不读取超出上下文头部**（头部带 abi 字段，所以旧头分配的上下文会被报告为不匹配，而不是被越界读取） |
| 线程安全 | 是 |
| 常数时间 | 是 |

### `aead_mode_name`

```c
const char *aead_mode_name(aead_mode mode);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | **永不为 NULL**：`"ECB"`、`"CBC"`、`"CFB128"`、`"OFB"`、`"CTR"`、`"XTS"`、`"CMAC"`、`"GCM"`、`"CCM"`、`"EAX"`、`"OCB"`、`"SIV"`、`"GCM-SIV"`、`"ChaCha20-Poly1305"`、`"XChaCha20-Poly1305"`、`"none"`、`"unknown"` |
| 错误码 | 无 |
| 线程安全 | 是。静态存储，永不释放 |
| 常数时间 | 不适用 |

---

## 另见

- [`aead.h`](aead.zh.md) — 伞头文件、算法注册表、C++ RAII 契约
- [`aead_version.h`](aead_version.zh.md) — 版本与 ABI 检查
- [guide/security.zh.md](../guide/security.zh.md) — 安全模型与清零保证
