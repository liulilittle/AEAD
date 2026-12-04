# 摘要库与 XOF / Digests and XOFs

简体中文 | [English](digests.en.md)

---

## 两种入口

### 1. 通用上下文（算法是运行时值）

```c
#include <aead/aead.h>
#include <aead/aead_digest.h>

aead_digest_ctx ctx;
uint8_t out[64];
size_t out_len = 0;

aead_digest_init(&ctx, AEAD_DIGEST_SHA256);
aead_digest_update(&ctx, part1, part1_len);
aead_digest_update(&ctx, part2, part2_len);
aead_digest_final(&ctx, out, sizeof(out), &out_len);
aead_digest_clear(&ctx);
```

**优点**：算法可以是一个变量，一个代码路径服务 16 种算法。
**上下文大小**：固定 512 字节（`AEAD_DIGEST_CTX_BYTES`）。

### 2. 固定大小便捷包装

```c
uint8_t digest[64];
aead_sha512(data, len, digest);        /* 固定 64 字节输出，无 out_cap */
aead_blake2b(data, len, digest);       /* 固定 64 字节 */
```

**优点**：没有 `out_cap` 参数，输出大小在类型系统里。
**缺点**：算法在编译期固定。

注意 `aead_sha256()` 在 `aead_kdf.h`（因为 HKDF 需要它），不在
`aead_digest.h`。

---

## 18 种算法

| 算法 | 输出 | 分组 | 遗留 | 性能 vs OpenSSL |
| --- | --- | --- | --- | --- |
| MD5 | 16 | 64 | **是** | 0.83x |
| SHA-1 | 20 | 64 | **是** | 0.90x |
| SHA-224 | 28 | 64 | | 1.01x |
| SHA-256 | 32 | 64 | | **1.00x** |
| SHA-384 | 48 | 128 | | 0.67x |
| SHA-512 | 64 | 128 | | 0.66x |
| SHA-512/224 | 28 | 128 | | 0.67x |
| SHA-512/256 | 32 | 128 | | 0.66x |
| SHA3-224 | 28 | 144 | | 0.65x |
| SHA3-256 | 32 | 136 | | 0.59x |
| SHA3-384 | 48 | 104 | | 0.66x |
| SHA3-512 | 64 | 72 | | 0.57x |
| SHAKE128 | XOF | 168 | | 0.59x |
| SHAKE256 | XOF | 136 | | 0.56x |
| **BLAKE2b** | 64 | 128 | | **1.08-1.11x** |
| BLAKE2s | 32 | 64 | | 0.63x |
| SM3 | 32 | 64 | | — |
| Ascon-Hash256 | 32 | 8 | | — |

`—` 表示 OpenSSL 没有对应实现，无可比数据。

**只有 BLAKE2b 与 SHA-256 达到或超过 OpenSSL。** 其余更慢，原因见下。

### 为什么 SHA-512 家族慢（0.66-0.68x）

AVX2 内核只向量化了消息调度，单流没有第二条消息可以交错。SHA-512 每块 80 轮，
每轮依赖前一轮，所以单流是串行的。要缩小差距需要**多缓冲**（同时处理多条独立
消息），而那改变了 API 形状。

### 为什么 SHA3/SHAKE 慢（0.56–0.66x）

Keccak 的轮函数是串行的，AVX-512 路径能向量化的部分有限。SHA3-512 尤其慢
（0.57x），因为它的吸收率最低（72 字节/置换）。

### 为什么 BLAKE2b 快（1.03x）

BLAKE2b 的轮函数天然适合 SIMD：G 函数在每个 64 位字上独立，可以并行。

---

## 标记遗留算法

```c
if (aead_digest_is_legacy(alg)) {
    /* MD5 或 SHA-1：明确标注这里用了遗留算法 */
}
```

**为什么单独一个函数**：让代码能明确表达"我知道这是遗留算法"，而不是把这个
事实藏在注释里。MD5 与 SHA-1 都不应在新协议中使用。

---

## XOF（SHAKE）

XOF 是**可扩展输出函数**：吸收一次，然后可以挤压任意多字节。

```c
aead_digest_ctx ctx;
uint8_t out[64];

aead_xof_init(&ctx, AEAD_DIGEST_SHAKE256);
aead_xof_update(&ctx, data, data_len);

/* 分两次挤压：拼接等于一次挤压 64 字节 */
aead_xof_squeeze(&ctx, out, 32);
aead_xof_squeeze(&ctx, out + 32, 32);

aead_digest_clear(&ctx);
```

**关键区别**：`aead_xof_squeeze` 的 `len` 是**输出字节数**，不是容量。这与
`aead_digest_final` 的 `out_cap` 相反。

### 多次 squeeze 是合法的

第一次 squeeze 终结吸收阶段，之后每次 squeeze 继续同一流。所以：

```c
aead_xof_squeeze(&ctx, a, 16);
aead_xof_squeeze(&ctx, b, 16);
/* a || b == 一次挤压 32 字节 */
```

可编译示例：`docs/snippets/snippet_digests.c`。

### `aead_digest()` 对 XOF 的行为

```c
uint8_t out[100];
size_t out_len = 0;
/* 对 XOF，out_cap 就是要挤压的字节数 */
aead_digest(AEAD_DIGEST_SHAKE128, data, data_len, out, sizeof(out), &out_len);
assert(out_len == 100);
```

---

## `out_len` 可以为 NULL

```c
/* 合法：不需要知道写入了多少字节 */
aead_digest_final(&ctx, out, sizeof(out), NULL);
```

这是 C API 明确允许的（实测验证）。C++ 封装提供了两个重载：

```cpp
h.final(out, sizeof(out), &n);   /* 报告长度 */
h.final(out, sizeof(out));       /* 不报告 */
```

---

## 清空上下文

```c
aead_digest_clear(&ctx);
```

**清除整个 512 字节**，不只是用到的部分。这样上下文可以安全地跨算法复用：
上一个算法的残留状态不会泄漏到下一个算法。

---

## 十六进制输出（C++ 封装）

```cpp
aead::hash h;
h.init(AEAD_DIGEST_SHA256);
h.update(data, len);

char hex[65];              /* 32 字节 × 2 + NUL */
h.hexdigest(hex, sizeof(hex));
/* hex == "fdeab9ac..." */
```

`hexdigest()` 在内部用一个临时缓冲区，输出后立即清零它。

---

## MAC

三个 MAC 构造，都支持流式与一次性：

### HMAC-SHA256

```c
uint8_t mac[32];
aead_hmac_sha256(key, key_len, data, data_len, mac);

/* 常数时间验证 */
if (aead_hmac_sha256_verify(key, key_len, data, data_len, mac) == AEAD_OK) {
    /* 匹配 */
}
```

任意密钥长度；超过 64 字节的密钥先被哈希（RFC 2104）。

### CMAC-AES / CMAC-SM4

```c
uint8_t mac[16];
aead_cmac(&key, data, data_len, mac, 16);   /* 截断到 16 字节（完整长度） */

/* 截断到 8 字节 */
aead_cmac(&key, data, data_len, mac, 8);    /* 取最左 8 字节 */
```

`tag_len` 为 1..16。截断取最左字节（SP 800-38B 6.3）。

### Poly1305

```c
uint8_t mac[16];
aead_poly1305(one_time_key, data, data_len, mac);

if (aead_poly1305_verify(one_time_key, data, data_len, mac) == AEAD_OK) {
    /* 匹配 */
}
```

**一次性密钥**：同一个密钥绝不能认证两条消息。本库在结构上强制这一点
（`final` 之后 `update` 返回 `AEAD_ERR_STATE`），但**不阻止**你用同一密钥
重新 init。那仍然是调用方的错误。

---

## 性能测量方法

如果你想自己复现上表：

```sh
cmake --build <build-dir> --target bench_digest
./<build-dir>/tests/digest/bench_digest
```

方法学：
- TSC cycles/byte，仅此一种指标
- 同进程 A/B/B/A 交错，中位数（≥9 次）
- 64 KiB 缓冲区（1 KiB 被 EVP 初始化开销主导，禁用）
- 3 秒忙等预热
- **计时区域只包含 update**；EVP 上下文创建与 init 都在计时之外（否则会把
  上下文创建算进 OpenSSL 头上，虚高比值约 20%）

---

## 另见

- [`aead_digest.h`](../api/aead_digest.zh.md) — 完整参考
- [`aead_kdf.h`](../api/aead_kdf.zh.md) — SHA-256 / HMAC / HKDF
- [`aead_modes.h`](../api/aead_modes.zh.md) — CMAC / GHASH / POLYVAL
- `docs/snippets/snippet_digests.c` — 可编译示例
