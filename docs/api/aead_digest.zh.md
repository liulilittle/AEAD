# `aead_digest.h` — 消息摘要与可扩展输出函数（XOF）

[English](aead_digest.en.md) | 简体中文

---

## 函数与常量

本头文件是**追加式**的：它不改变任何已冻结的 1.x 头文件。所有算法共享同一个
512 字节上下文，所以调用方可以在运行时选择算法；每个算法也都有一个固定大小的
一次性便捷包装。

分派的硬件加速是运行时门控的；一次调用**永不**执行 CPU 未声明的指令。选择可以
用 `AEAD_DIGEST_BACKEND` 环境变量固定（`soft`、`shani`、`avx2`、`avx512`）。

| 算法 id | 输出字节 | 说明 |
| --- | --- | --- |
| `AEAD_DIGEST_NONE` | — | 哨兵 |
| `AEAD_DIGEST_MD5` | 16 | 遗留 |
| `AEAD_DIGEST_SHA1` | 20 | 遗留 |
| `AEAD_DIGEST_SHA224` | 28 | |
| `AEAD_DIGEST_SHA256` | 32 | |
| `AEAD_DIGEST_SHA384` | 48 | |
| `AEAD_DIGEST_SHA512` | 64 | |
| `AEAD_DIGEST_SHA512_224` | 28 | |
| `AEAD_DIGEST_SHA512_256` | 32 | |
| `AEAD_DIGEST_SHA3_224` | 28 | |
| `AEAD_DIGEST_SHA3_256` | 32 | |
| `AEAD_DIGEST_SHA3_384` | 48 | |
| `AEAD_DIGEST_SHA3_512` | 64 | |
| `AEAD_DIGEST_SHAKE128` | 0（XOF） | 任意长度 |
| `AEAD_DIGEST_SHAKE256` | 0（XOF） | 任意长度 |
| `AEAD_DIGEST_BLAKE2B` | 64 | |
| `AEAD_DIGEST_BLAKE2S` | 32 | |
| `AEAD_DIGEST_SM3` | 32 | GB/T 32905-2016 |
| `AEAD_DIGEST_ASCON_HASH256` | 32 | NIST SP 800-232 |
| `AEAD_DIGEST_COUNT` | — | 哨兵 |

共 **18 个**算法（不含哨兵）。

---

## 元数据

### `aead_digest_out_bytes`

```c
size_t aead_digest_out_bytes(aead_digest_alg alg);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | 摘要输出字节数；**XOF 返回 0**；无效算法返回 0 |
| 错误码 | 无 |
| 线程安全 | 是。静态值 |
| 常数时间 | 是 |

**XOF 返回 0 是设计**：SHAKE 的输出长度由调用方决定，所以没有"摘要大小"。

### `aead_digest_block_bytes`

```c
size_t aead_digest_block_bytes(aead_digest_alg alg);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | 分组大小：MD5/SHA-1/SHA-224/256/SHA3-224/256/BLAKE2s 为 64；SHA-384/512/SHA-512-224/256/SHA3-384/512/BLAKE2b 为 128；SHAKE128 为 168；SHAKE256 为 136 |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 是 |

### `aead_digest_name`

```c
const char *aead_digest_name(aead_digest_alg alg);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | **永不为 NULL**：`"MD5"`、`"SHA-1"`、`"SHA-224"`、`"SHA-256"`、`"SHA-384"`、`"SHA-512"`、`"SHA-512/224"`、`"SHA-512/256"`、`"SHA3-224"`、`"SHA3-256"`、`"SHA3-384"`、`"SHA3-512"`、`"SHAKE128"`、`"SHAKE256"`、`"BLAKE2b"`、`"BLAKE2s"`、`"SM3"`、`"Ascon-Hash256"`、`"none"`、`"unknown"` |
| 错误码 | 无 |
| 线程安全 | 是。静态存储 |
| 常数时间 | 不适用 |

### `aead_digest_is_legacy`

```c
int aead_digest_is_legacy(aead_digest_alg alg);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | MD5 或 SHA-1 时返回 1 |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 是 |

**为什么单独一个函数**：让代码能明确标注"这里用了遗留算法"，而不是把这个
事实藏在注释里。

---

## 通用流式上下文

```c
#define AEAD_DIGEST_CTX_BYTES   512u
#define AEAD_DIGEST_CTX_ALIGN   64u

typedef struct aead_digest_ctx {
    AEAD_ALIGN(AEAD_DIGEST_CTX_ALIGN) uint8_t opaque[AEAD_DIGEST_CTX_BYTES];
} aead_digest_ctx;
```

512 字节是按最大算法（SHA3-512 / SHAKE，200 字节状态 + 168 字节吸收缓冲区）
定的大小，留有余量。

### `aead_digest_init`

```c
aead_status aead_digest_init(aead_digest_ctx *ctx, aead_digest_alg alg);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `ctx` — 调用方存储；`alg` — 算法 id（**不能是 XOF**，XOF 请用 `aead_xof_init`） |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`（无效算法或 XOF） |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_digest_update`

```c
aead_status aead_digest_update(aead_digest_ctx *ctx,
                               const uint8_t *data, size_t len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `data` — 任意长度，含 0 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_CTX_CORRUPT`、`AEAD_ERR_INVALID_ARG`（XOF 上下文）、`AEAD_ERR_STATE` |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_digest_final`

```c
aead_status aead_digest_final(aead_digest_ctx *ctx, uint8_t *out,
                              size_t out_cap, size_t *out_len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `out` — 输出；`out_cap` — 必须 ≥ 摘要大小；**`out_len` — 可为 NULL**（实测合法，只有非 NULL 时才写入） |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`（`ctx` 或 `out` 为 NULL）、`AEAD_ERR_CTX_CORRUPT`、`AEAD_ERR_STATE`（已 final 或未 init）、`AEAD_ERR_INVALID_ARG`（XOF 上下文，请用 `aead_xof_squeeze`）、`AEAD_ERR_BUFFER_TOO_SMALL`（`out_cap < 摘要大小`） |
| 定长算法 | **永不接受小于其摘要的 `out_cap`** |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_digest_clear`

```c
void aead_digest_clear(aead_digest_ctx *ctx);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | NULL 安全 |
| 返回 | 无。清除**整个** 512 字节（不只是用到的部分），使上下文可以安全地跨算法复用 |
| 错误码 | 无 |
| 幂等性 | 对 NULL 安全、两次安全 |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

### `aead_digest`（一次性，通用）

```c
aead_status aead_digest(aead_digest_alg alg, const uint8_t *data,
                        size_t len, uint8_t *out, size_t out_cap,
                        size_t *out_len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `data` — `len == 0` 时可为 NULL；`out_cap` — 定长算法必须 ≥ 摘要大小；**XOF 算法时 `out_cap` 就是要挤压的字节数** |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`、`AEAD_ERR_BUFFER_TOO_SMALL` |
| `out_len` | 可为 NULL。定长算法写入摘要大小；XOF 写入 `out_cap` |
| 线程安全 | 是（内部上下文在栈上，用后清零） |
| 常数时间 | 是 |

---

## 一次性便捷封装

每个定长算法还有一个专用一次性函数（算法已固化，无需 `aead_digest_alg` 参数）：

```c
aead_status aead_<alg>(const uint8_t *d, size_t n, uint8_t *out);
```

| 函数 | 输出 |
| --- | --- |
| `aead_md5` | 16 |
| `aead_sha1` | 20 |
| `aead_sha224` | 28 |
| `aead_sha256` | 32 |
| `aead_sha384` | 48 |
| `aead_sha512` | 64 |
| `aead_sha512_224` | 28 |
| `aead_sha512_256` | 32 |
| `aead_sha3_224` | 28 |
| `aead_sha3_256` | 32 |
| `aead_sha3_384` | 48 |
| `aead_sha3_512` | 64 |
| `aead_blake2b` | 64 |
| `aead_blake2s` | 32 |
| `aead_sm3` | 32 |
| `aead_ascon_hash256` | 32 |

两个 XOF 变长，故保留显式长度参数：

```c
aead_status aead_shake128(const uint8_t *d, size_t n, uint8_t *out,
                          size_t out_len);
aead_status aead_shake256(const uint8_t *d, size_t n, uint8_t *out,
                          size_t out_len);
```

全部与通用 `aead_digest` 契约一致：`d` 在 `n == 0` 时可为 NULL，输出缓冲
至少为摘要长度，返回码为 `AEAD_OK`、`AEAD_ERR_NULL_PTR`、
`AEAD_ERR_INVALID_ARG`、`AEAD_ERR_BUFFER_TOO_SMALL`。

---

## XOF（SHAKE）

```c
aead_status aead_xof_init(aead_digest_ctx *ctx, aead_digest_alg alg);
aead_status aead_xof_update(aead_digest_ctx *ctx,
                            const uint8_t *data, size_t len);
aead_status aead_xof_squeeze(aead_digest_ctx *ctx, uint8_t *out,
                             size_t len);
```

| 项目 | 说明 |
| --- | --- |
| `alg` | 必须是 `AEAD_DIGEST_SHAKE128` 或 `AEAD_DIGEST_SHAKE256`；其他是 `AEAD_ERR_INVALID_ARG` |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`、`AEAD_ERR_CTX_CORRUPT`、`AEAD_ERR_STATE` |
| **多次 squeeze** | **合法**。第一次 squeeze 终结吸收阶段，之后每次 squeeze 继续同一流，所以各次输出拼接等于一次挤压总长度 |
| 线程安全 | 每对象安全 |
| 常数时间 | 是 |

**`aead_xof_squeeze` 的 `len` 是输出字节数**，不是容量。这是它与
`aead_digest_final` 的 `out_cap` 的关键区别。

---

## 每算法一次性便捷包装

固定大小输出，不需要 `out_cap`。

| 函数 | 输出 |
| --- | --- |
| `aead_md5(d, n, out[16])` | 16 |
| `aead_sha1(d, n, out[20])` | 20 |
| `aead_sha224(d, n, out[28])` | 28 |
| `aead_sha384(d, n, out[48])` | 48 |
| `aead_sha512(d, n, out[64])` | 64 |
| `aead_sha512_224(d, n, out[28])` | 28 |
| `aead_sha512_256(d, n, out[32])` | 32 |
| `aead_sha3_224(d, n, out[28])` | 28 |
| `aead_sha3_256(d, n, out[32])` | 32 |
| `aead_sha3_384(d, n, out[48])` | 48 |
| `aead_sha3_512(d, n, out[64])` | 64 |
| `aead_shake128(d, n, out, out_len)` | `out_len` |
| `aead_shake256(d, n, out, out_len)` | `out_len` |
| `aead_blake2b(d, n, out[64])` | 64 |
| `aead_blake2s(d, n, out[32])` | 32 |

| 项目 | 说明 |
| --- | --- |
| 参数 | `d` — 输入，`n == 0` 时可为 NULL |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR` |
| 线程安全 | 是 |
| 常数时间 | 是 |

注意 `aead_sha256()` 在 `aead_kdf.h` 中（因为 HKDF 需要它），不在本头文件里。

---

## 性能与诚实限制

本机实测（64 KiB，TSC cpb，OpenSSL 3.0.13 同进程对比）：

| 算法 | 本库 | OpenSSL | 比值 | 说明 |
| --- | --- | --- | --- | --- |
| SHA-256 | 1.07 | 1.07 | **1.00x** | 持平 |
| SHA-224 | 1.07 | 1.08 | 1.01x | |
| **BLAKE2b** | **1.87-2.07** | **2.06-2.25** | **1.08-1.11x** | **超过 OpenSSL** |
| SHA-1 | 1.10 | 0.99 | 0.90x | |
| MD5 | 3.01 | 2.50 | 0.83x | |
| SHA-512 | 3.42-3.69 | 2.29-2.52 | **0.66-0.68x** | 见下 |
| SHA-384 | 3.30 | 2.20 | 0.67x | |
| SHA-512/224 | 3.30 | 2.20 | 0.67x | |
| SHA-512/256 | 3.30 | 2.19 | 0.66x | |
| SHA3-224 | 5.43 | 3.55 | 0.65x | |
| SHA3-256 | 6.36 | 3.76 | 0.59x | |
| SHA3-384 | 7.44 | 4.91 | 0.66x | |
| SHA3-512 | 12.37 | 7.01 | 0.57x | |
| SHAKE128 | 5.41 | 3.20 | 0.59x | |
| SHAKE256 | 6.64 | 3.71 | 0.56x | |
| BLAKE2s | 5.50 | 3.45 | 0.63x | |

**SHA-512 家族约 0.66x OpenSSL 的原因**：AVX2 内核只向量化了消息调度，单流
没有第二条消息可以交错。要缩小差距需要多缓冲（同时处理多条独立消息），而那
改变了 API 形状。

**SHA3/SHAKE 约 0.56–0.66x**：Keccak 的轮函数是串行的，AVX-512 路径能向量化
的部分有限。

**BLAKE2b 是唯一超过 OpenSSL 的摘要**（1.03–1.10x，取决于测量条件），因为它的
轮函数天然适合 SIMD。

详见 [performance.md](../performance.md)。

---

## 另见

- [`aead_kdf.h`](aead_kdf.zh.md) — SHA-256 / HMAC / HKDF
- [guide/digests.zh.md](../guide/digests.zh.md) — 用法指南
