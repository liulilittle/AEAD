# `aead.h` — 伞头文件、算法注册表、C++ RAII 契约

[English](aead.en.md) | 简体中文

---

## 概述

包含本头文件会拉入**所有**公共声明。只需要一个算法的翻译单元可以改为包含
对应的窄头文件；所有窄头文件都是自包含的。

### 包含图（无环；`aead_common.h` 无依赖）

```
aead.h
 +-- aead_common.h          (no dependencies)
 +-- aead_version.h    -> aead_common.h
 +-- aead_cpu.h        -> aead_common.h
 +-- aead_aes.h        -> aead_common.h
 +-- aead_sm4.h        -> aead_common.h
 +-- aead_chacha20.h   -> aead_common.h
 +-- aead_poly1305.h   -> aead_common.h
 +-- aead_modes.h      -> aead_common.h
 +-- aead_aead.h       -> aead_common.h, aead_cpu.h, aead_modes.h
 +-- aead_kdf.h        -> aead_common.h
```

**注意**：`aead.h` **不**包含 `aead_digest.h`、`aead_pq.h`、`aead_pq_sig.h`。
这三个是追加式头文件，必须显式包含。

---

## 库生命周期

### `aead_init`

```c
aead_status aead_init(void);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | 无 |
| 返回 | `AEAD_OK`，或某个后端自检失败时的 `AEAD_ERR_INTERNAL` |
| 错误码 | `AEAD_ERR_INTERNAL` |
| 线程安全 | 是。幂等，可并发调用 |
| 常数时间 | 不适用 |

**调用本函数永远不是必需的**：每个入口点都会惰性初始化后端分派器。它存在
只是为了让调用方能在确定的时点支付 CPUID 开销，并在处理任何密钥之前观察到
自检失败。

### `aead_selftest_all`

```c
aead_status aead_selftest_all(void);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | 无 |
| 返回 | 所有 CPU 支持的已编入后端的内置 KAT 全部通过时返回 `AEAD_OK` |
| 错误码 | `AEAD_ERR_INTERNAL`（某个后端 KAT 不匹配） |
| 线程安全 | 是 |
| 常数时间 | 不适用 |

---

## 算法注册表

### 注册表标志

| 值 | 名称 | 含义 |
| --- | --- | --- |
| `0x01` | `AEAD_ALG_AEAD` | AEAD 构造 |
| `0x02` | `AEAD_ALG_ONE_SHOT` | 提供一次性 API |
| `0x04` | `AEAD_ALG_STREAMING` | 提供流式 API |
| `0x08` | `AEAD_ALG_IN_PLACE` | 支持精确就地 |
| `0x10` | `AEAD_ALG_VAR_TAG` | 标签长度可选 |
| `0x20` | `AEAD_ALG_VAR_NONCE` | nonce 长度可选 |
| `0x40` | `AEAD_ALG_SIMD` | 有 SIMD 后端 |
| `0x80` | `AEAD_ALG_DETERMINISTIC` | SIV 家族：不需要 nonce |
| `0x100` | `AEAD_ALG_TWO_KEY` | 需要 `aead_siv_key` |
| `0x200` | `AEAD_ALG_RAW_KEY` | 需要原始 32 字节密钥 |

### `aead_alg_info`

```c
typedef struct aead_alg_info {
    aead_cipher cipher;
    aead_mode   mode;
    const char *name;
    size_t      key_len;
    size_t      iv_len;         /* preferred nonce length; 0 if none        */
    size_t      block_len;      /* 16, 64, or 1 for stream constructions    */
    size_t      tag_len;        /* preferred tag length; 0 if not an AEAD   */
    uint32_t    flags;
} aead_alg_info;
```

所有指针指向静态存储，永不需释放。

### `aead_alg_count`

```c
size_t aead_alg_count(void);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | 已注册的 (cipher, mode) 对数；对给定构建固定 |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 是 |

### `aead_alg_get`

```c
aead_status aead_alg_get(size_t index, aead_alg_info *info);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `index` — `0 .. aead_alg_count()-1`；`info` — 输出 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`（index 越界） |
| 线程安全 | 是 |
| 常数时间 | 是 |

**注册表顺序在一个大版本内只追加**，所以由 `aead_alg_get()` 得到的索引在
MINOR 版本间保持含义。这就是索引式枚举安全、而裸 enum 不安全的原因。

### `aead_alg_find`

```c
aead_status aead_alg_find(const char *name, aead_alg_info *info);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `name` — 大小写不敏感；接受 `aead_alg_info.name` 的拼写，外加 `"AES128-GCM"`、`"AES-128/GCM"`、`"chacha20-poly1305"`；`info` — 输出 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_NOT_SUPPORTED`（无此名称） |
| 线程安全 | 是 |
| 常数时间 | 否（按名称查找，名称不是秘密） |

---

## C++ RAII 契约

C API 是契约。这些包装**不增加任何链接要求**，存在的目的是让 C++ 调用方在
**每一条**退出路径上都得到正确的清零。

| 编号 | 内容 |
| --- | --- |
| R1 | **所有权**。包装按值拥有恰好一个上下文，用对应的 `aead_*_clear()` 销毁，绝不 `free`。永不分配。 |
| R2 | **只可移动**。可移动构造、可移动赋值，不可复制。移动传输字节并**清零源**，所以被移动后的对象可安全销毁、可安全重新初始化。 |
| R3 | **不抛异常**。包装不抛异常。init 返回 `aead_status`，必须检查。默认构造的包装是"未初始化"：上下文全零，所以每个操作返回 `AEAD_ERR_STATE`（块操作返回 `AEAD_ERR_CTX_CORRUPT`，因为 magic 不匹配）。 |
| R4 | **销毁时清零**。析构调用 `clear()`，**然后**用 volatile 循环清零原始字节：对单个 `clear()` 缺陷的纵深防御，且比它保护的调度更便宜。 |
| R5 | **线程**。同一个对象的并发使用不安全。不同对象在不同线程上安全。共享 `const` 密钥上下文安全，因为每个一次性操作都是 const 且只写栈局部状态（不变式 I8）。 |
| R6 | **ABI**。包装按值嵌入上下文，因此不得跨 ABI 变更。`aead_check_abi()` 在启动时是守卫。 |
| R7 | **零开销在编译期被证明**：本头文件中的 `static_assert` 检查每个包装的 `sizeof(wrapper) == AEAD_*_BYTES`。 |

### `aead::ctx_owner` 与类型别名

```cpp
namespace aead {
inline void wipe(void *p, std::size_t len) noexcept;

template <typename Ctx, void (*Clear)(Ctx *), std::size_t Bytes>
class ctx_owner {
public:
    ctx_owner() noexcept;
    ~ctx_owner() noexcept;
    ctx_owner(ctx_owner &&other) noexcept;
    ctx_owner &operator=(ctx_owner &&other) noexcept;
    Ctx *get() noexcept;
    const Ctx *get() const noexcept;
    Ctx &operator*() noexcept;
    const Ctx &operator*() const noexcept;
    void reset() noexcept;
};

typedef ctx_owner<aead_key, aead_key_clear, AEAD_KEY_BYTES> key;
typedef ctx_owner<aead_siv_key, aead_siv_key_clear, AEAD_SIV_KEY_BYTES> siv_key;
typedef ctx_owner<aead_stream_ctx, aead_stream_clear, AEAD_STREAM_CTX_BYTES> mode_stream;
typedef ctx_owner<aead_xts_ctx, aead_xts_clear, AEAD_XTS_CTX_BYTES> xts;
typedef ctx_owner<aead_cmac_ctx, aead_cmac_clear, AEAD_CMAC_CTX_BYTES> cmac;
typedef ctx_owner<aead_ghash_ctx, aead_ghash_clear, AEAD_GHASH_CTX_BYTES> ghash;
typedef ctx_owner<aead_polyval_ctx, aead_polyval_clear, AEAD_POLYVAL_CTX_BYTES> polyval;
typedef ctx_owner<aead_chacha20_ctx, aead_chacha20_clear, AEAD_CHACHA20_CTX_BYTES> chacha20;
typedef ctx_owner<aead_poly1305_ctx, aead_poly1305_clear, AEAD_POLY1305_CTX_BYTES> poly1305;
typedef ctx_owner<aead_gcm_stream, aead_gcm_stream_clear, AEAD_GCM_STREAM_BYTES> gcm_stream;
typedef ctx_owner<aead_ccm_stream, aead_ccm_stream_clear, AEAD_CCM_STREAM_BYTES> ccm_stream;
typedef ctx_owner<aead_eax_stream, aead_eax_stream_clear, AEAD_EAX_STREAM_BYTES> eax_stream;
typedef ctx_owner<aead_ocb_stream, aead_ocb_stream_clear, AEAD_OCB_STREAM_BYTES> ocb_stream;
typedef ctx_owner<aead_ccp_stream, aead_chacha20_poly1305_stream_clear, AEAD_CCP_STREAM_BYTES> ccp_stream;
typedef ctx_owner<aead_sha256_ctx, aead_sha256_clear, AEAD_SHA256_CTX_BYTES> sha256;
typedef ctx_owner<aead_hmac_sha256_ctx, aead_hmac_sha256_clear, AEAD_HMAC_SHA256_CTX_BYTES> hmac_sha256;
typedef ctx_owner<aead_hkdf_sha256_ctx, aead_hkdf_sha256_expand_clear, AEAD_HKDF_SHA256_CTX_BYTES> hkdf_sha256;
}
```

| 项目 | 说明 |
| --- | --- |
| `get()` / `operator*` | 取底层 C 上下文的指针 / 引用 |
| `reset()` | 清零并回到"未初始化"状态。幂等 |
| 错误码 | 无（这些是 RAII 容器，不返回状态） |
| 线程安全 | 见 R5 |
| 常数时间 | 析构的清零是常数时间 |

`aead.hpp` 在此之上追加了 `aead::aead_cipher`、`aead::aead_stream`、
`aead::hash`、`aead::shake`、`aead::mac`、`aead::kdf`、`aead::mlkem`、
`aead::mldsa`、`aead::cpu`、`aead::backend` 与 `aead::error`。
详见 [guide/quickstart.zh.md](../guide/quickstart.zh.md)。

---

## 另见

- [`aead_common.h`](aead_common.zh.md) — 核心类型与状态码
- [`aead_version.h`](aead_version.zh.md) — 版本与 ABI 检查
