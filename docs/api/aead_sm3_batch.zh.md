# `aead_sm3_batch.h` — 多消息 SM3 批处理 API（GB/T 32905-2016）

[English](aead_sm3_batch.en.md) | 简体中文

---

## 函数与常量

本头文件是**附加的**：不改动任何冻结的 1.x 头文件。它把 **n 条相互独立的消息**
一起哈希（每条消息一个 SIMD 通道），这是在 x86 上加速 SM3 的唯一途径
（SM3 没有 SHA-NI 式扩展）。

单条 SM3 流是串行 Merkle-Damgard 链——块 N 的压缩喂给块 N+1——因此单条消息
无法拆分到多个通道。而 n 条**相互独立**的消息之间没有这种依赖，所以它们的
公共满块前缀在一个多通道内核中处理（AVX2 8 通道，AVX-512 16 通道），
再处理各消息的尾部。

单条消息的 `aead_sm3()` 契约不变：`aead_sm3_batch(msgs, lens, 1, outs)`
与它逐位一致。

后端选择与 `aead_digest.h` 相同的运行时门控：调用**绝不**执行 CPU 未
通告的指令；当无可用 x86 内核时回退到便携内核。遵循 `AEAD_DIGEST_BACKEND`，
因此测试可强制便携路径并证明批处理结果一致。

---

## 常量

| 常量 | 值 | 含义 |
| --- | --- | --- |
| `AEAD_SM3_BATCH_MAX` | `32u` | 单次批处理调用的最大独立消息数 |
| `AEAD_SM3_BATCH_CTX_BYTES` | `4096u` | 流式上下文大小 |
| `AEAD_SM3_BATCH_CTX_ALIGN` | `64u` | 流式上下文对齐 |

`AEAD_SM3_BATCH_MAX` = 32 覆盖一轮 AVX-512（16 通道）加下一轮，
并保证流式上下文低于 4 KiB。

---

## 一次性接口

### `aead_sm3_batch`

```c
aead_status aead_sm3_batch(const uint8_t *const *msgs,
                           const size_t *lens, size_t n,
                           uint8_t *outs);
```

| 项 | 说明 |
| --- | --- |
| `n` | 必须在 `[1, AEAD_SM3_BATCH_MAX]` |
| `msgs[i]` | 指向第 i 条消息（仅当 `lens[i]` 为 0 时允许 NULL） |
| `lens[i]` | 第 i 条消息的长度 |
| `outs` | `n * 32` 连续字节；第 i 条摘要写入 `outs + 32 * i` |
| 返回 | `AEAD_OK`、`AEAD_ERR_NULL_PTR` 或 `AEAD_ERR_INVALID_ARG` |
| 线程安全 | 是（无共享状态） |
| 常量时间 | 否——消息长度依赖数据 |

---

## 流式接口

### `aead_sm3_batch_init`

```c
aead_status aead_sm3_batch_init(aead_sm3_batch_ctx *ctx, size_t n);
```

为恰好 `n` 条独立流初始化批处理上下文
（`1 <= n <= AEAD_SM3_BATCH_MAX`）。

### `aead_sm3_batch_update`

```c
aead_status aead_sm3_batch_update(aead_sm3_batch_ctx *ctx, size_t lane,
                                  const uint8_t *data, size_t len);
```

向流 `lane` 吸收 `len` 字节（`0 <= lane < n`，n 来自 init）。

### `aead_sm3_batch_final`

```c
aead_status aead_sm3_batch_final(aead_sm3_batch_ctx *ctx, size_t lane,
                                 uint8_t out[32]);
```

把流 `lane` 的 32 字节摘要写入 `out` 并标记该流已完成。各流独立结束；
其余流仍可继续吸收。

### `aead_sm3_batch_clear`

```c
void aead_sm3_batch_clear(aead_sm3_batch_ctx *ctx);
```

清零上下文。

---

## 流式上下文

```c
typedef struct aead_sm3_batch_ctx {
    AEAD_ALIGN(AEAD_SM3_BATCH_CTX_ALIGN) uint8_t opaque[AEAD_SM3_BATCH_CTX_BYTES];
} aead_sm3_batch_ctx;
```

不透明、64 字节对齐、4096 字节。可在堆上或静态分配；禁止检查其内容。

---

## 示例

```c
const uint8_t *msgs[2] = { a, b };
size_t lens[2] = { sizeof a, sizeof b };
uint8_t digests[64];

aead_status st = aead_sm3_batch(msgs, lens, 2, digests);
/* digests[0..31]  = SM3(a) */
/* digests[32..63] = SM3(b) */
```

---

## 另见

- [`aead_digest.h`](aead_digest.zh.md) — 单流摘要与 XOF
- `tests/digest/test_digest_sm3_batch.c` — 批处理 KAT 与差分测试
