# `aead_pq_slhdsa.h` — 后量子签名：SLH-DSA（FIPS-205，SPHINCS+）

[English](aead_pq_slhdsa.en.md) | 简体中文

---

## 概述

SLH-DSA 是 FIPS-205 标准化的**无状态哈希签名**方案。它由三部分组成：

- **WOTS+**（一次性签名）：用哈希链逐个字节签名。
- **FORS**（少次签名）：用 Merkle 树森林签名消息摘要。
- **Hypertree**：分层 Merkle 树结构，用于组合 WOTS+ 密钥。

实现严格遵循 FIPS-205，使用域分离哈希：

- SHA-2 家族使用 SHA-256/SHA-512，前置地址。
- SHAKE 家族使用 SHAKE256，布局为 `pub_seed || address || data`。
- PRF 函数按标准使用 HMAC-SHA 或 SHAKE 构造。
- 所有地址字段遵循 FIPS-205 第 4 节的精确字节布局。

参数覆盖全部 **12** 个已批准配置：SHA2/SHAKE × {128s, 128f, 192s, 192f,
256s, 256f}，其中 `s` = 小签名（慢），`f` = 快签名（大）。

**内存**：不分配，只在栈上运行。签名峰值约 32 KiB，密钥生成/验证显著更少。
每次调用在退出时清零秘密。

**验证对消息/签名内容是常数时间的。** 无效签名返回 `AEAD_ERR_AUTH_FAILED`，
结构错误有自己的错误码。密钥材料在返回前被清除。

| 算法 id | 说明 |
| --- | --- |
| `AEAD_PQ_SLHDSA_NONE` | 哨兵 |
| `AEAD_PQ_SLHDSA_SHA2_128S` … `_SHA2_256F` | SHA-2 家族，6 个参数集 |
| `AEAD_PQ_SLHDSA_SHAKE_128S` … `_SHAKE_256F` | SHAKE 家族，6 个参数集 |
| `AEAD_PQ_SLHDSA_COUNT` | 哨兵 |

---

## 尺寸查询

```c
size_t      aead_pq_slhdsa_public_key_bytes(aead_pq_slhdsa_alg a);
size_t      aead_pq_slhdsa_secret_key_bytes(aead_pq_slhdsa_alg a);
size_t      aead_pq_slhdsa_signature_bytes(aead_pq_slhdsa_alg a);
const char *aead_pq_slhdsa_name(aead_pq_slhdsa_alg a);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | 有效算法时**永不为 0**。静态值来自 FIPS-205 表 2 |
| 错误码 | 无。无效算法返回 0（`name` 返回 `"none"`/`"unknown"`） |
| 线程安全 | 是。静态值 |
| 常数时间 | 是 |

**签名大小差异极大**：`128s` 约 7.9 KiB，`128f` 约 17 KiB，`256s` 约 29.8 KiB。
用查询函数，不要硬编码。`s` 变体签名小但签名慢（更多 Merkle 树层），`f` 变体
反之。

---

## `aead_pq_slhdsa_keygen_derand`

```c
aead_status aead_pq_slhdsa_keygen_derand(
    aead_pq_slhdsa_alg a,
    const uint8_t sk_seed[16], const uint8_t sk_prf[16], const uint8_t pk_seed[16],
    uint8_t *pk, size_t pk_cap, uint8_t *sk, size_t sk_cap);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `sk_seed`、`sk_prf`、`pk_seed` — 各 16 字节种子（ACVP prompt 字段）。**注意**：头文件声明为 16 字节，但 192/256 位参数集内部使用 24/32 字节种子，调用方需按 ACVP 向量提供对应长度的缓冲区（见下方"契约问题"） |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`、`AEAD_ERR_BUFFER_TOO_SMALL` |
| SK 格式 | `[skSeed (N) \|\| skPrf (N) \|\| pkSeed (N) \|\| root (N)]`，N = n/8 字节 |
| PK 格式 | `[pkSeed (N) \|\| root (N)]` |
| N 的取值 | 128 位安全为 16，192 位为 24，256 位为 32 |
| 线程安全 | 是（无上下文，全在调用方栈上） |
| 常数时间 | 否（密钥生成不是安全关键路径） |

**确定性密钥生成是 KAT 要求**：ACVP 向量按这三个种子定义，所以必须能精确复现。
生产环境请用 `aead_pq_slhdsa_keygen`。

### 契约问题（需上游确认）

头文件把三个种子参数声明为 `const uint8_t sk_seed[16]`，但注释同时说明
"`N=16` for 128-bit, `N=24` for 192-bit, `N=32` for 256-bit"。在 C 里
`uint8_t x[16]` 作为参数等价于 `uint8_t *x`，所以**数组大小不参与类型检查**，
调用方传 24 或 32 字节不会产生编译错误或警告。但这意味着**契约没有在类型层面
表达**：一个按字面理解（只提供 16 字节）的调用方在 192/256 位参数集上会读越界。

在 192/256 位参数集上使用本函数时，必须提供 `N` 字节的缓冲区。这个问题已记录，
等待上游修正（更诚实的签名是 `const uint8_t *sk_seed` 加注释，或三个独立的
`_192` / `_256` 变体）。

---

## `aead_pq_slhdsa_keygen`

```c
aead_status aead_pq_slhdsa_keygen(
    aead_pq_slhdsa_alg a, uint8_t *pk, size_t pk_cap, uint8_t *sk, size_t sk_cap);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `pk`/`sk` — 输出，容量必须 ≥ 对应尺寸 |
| 返回 | `AEAD_OK`。使用内部 CSPRNG 钩子 |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_INTERNAL`（CSPRNG 失败） |
| 线程安全 | 是 |
| 常数时间 | 否 |

---

## `aead_pq_slhdsa_sign_derand`

```c
aead_status aead_pq_slhdsa_sign_derand(
    aead_pq_slhdsa_alg a, const uint8_t *sk, size_t sk_len,
    const uint8_t *msg, size_t msg_len, const uint8_t *ctx, size_t ctx_len,
    const uint8_t opt_rand[16],
    uint8_t *sig, size_t sig_cap, size_t *sig_len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `sk` — 私钥；`msg` — 待签消息；`ctx` — 域分离上下文，`ctx_len == 0` 时可为 NULL，最多 255 字节；`opt_rand` — 16 字节随机化值（FIPS-205 的 `optrand`）。**纯确定性模式传全零**；`sig` — 输出；`sig_len` — 输出签名长度 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`（`ctx_len > 255`）、`AEAD_ERR_BUFFER_TOO_SMALL` |
| 线程安全 | 是（无上下文，全在栈上） |
| 常数时间 | 签名过程本身是哈希计算，但**整体耗时依赖消息内容**（FORS 树的遍历路径）。SLH-DSA 没有拒绝采样循环，所以这一点比 ML-DSA 好；但"签名耗时与消息无关"仍不成立 |

**`opt_rand` 的语义**：在纯 SLH-DSA 中，`optrand` 参与 `R = PRF_msg(SK.prf,
optrand, M')`。全零 `optrand` 使签名完全确定性（同一消息两次签名相同）。这在
测试向量复现时需要，在生产中削弱了针对故障注入的鲁棒性。

---

## `aead_pq_slhdsa_sign`

```c
aead_status aead_pq_slhdsa_sign(
    aead_pq_slhdsa_alg a, const uint8_t *sk, size_t sk_len,
    const uint8_t *msg, size_t msg_len, const uint8_t *ctx, size_t ctx_len,
    uint8_t *sig, size_t sig_cap, size_t *sig_len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | 同上，但 `opt_rand` 由内部 CSPRNG 钩子新鲜生成（hedged 模式） |
| 返回 | `AEAD_OK` |
| 错误码 | 同上，外加 `AEAD_ERR_INTERNAL`（CSPRNG 失败） |
| 线程安全 | 是 |
| 常数时间 | 否（同 `_derand`） |

**hedged 是生产推荐**：同一消息两次签名产生不同输出，抗侧信道与故障注入。

---

## `aead_pq_slhdsa_verify`

```c
aead_status aead_pq_slhdsa_verify(
    aead_pq_slhdsa_alg a, const uint8_t *pk, size_t pk_len,
    const uint8_t *msg, size_t msg_len, const uint8_t *ctx, size_t ctx_len,
    const uint8_t *sig, size_t sig_len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `pk` — 公钥；`msg` — 消息；`ctx` — 上下文；`sig` — 待验证签名 |
| 返回 | 签名有效时 `AEAD_OK` |
| 错误码 | **`AEAD_ERR_AUTH_FAILED`**（签名无效）、`AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`（长度错误） |
| **关键区分** | **无效签名是 `AEAD_ERR_AUTH_FAILED`，不是结构错误** |
| 线程安全 | 是 |
| 常数时间 | **对消息/签名内容是常数时间的**。验证不会泄露哪一部分失败 |

**"常数时间"的准确含义**：验证的耗时只依赖参数集与消息长度，不依赖签名内容或
哪一步校验失败。它**不是**严格的常数时间（Merkle 树遍历的层数是参数集的常数，
但哈希次数随 `sig_len` 固定）。这个保证足以避免"通过错误码或耗时细分泄露失败
原因"的旁路。

---

## 与其他 PQC 签名的对比

| 项目 | ML-DSA（FIPS-204） | SLH-DSA（FIPS-205） |
| --- | --- | --- |
| 数学基础 | 模格 | 哈希（Merkle 树） |
| 公钥大小 | 1.3–2.6 KiB | 32–64 字节 |
| 私钥大小 | 2.5–4.9 KiB | 64–128 字节 |
| 签名大小 | 2.4–4.6 KiB | **7.9–29.8 KiB** |
| 签名速度 | 快 | **慢**（尤其 `s` 变体） |
| 验证速度 | 快 | 慢 |
| 常数时间签名 | **否**（拒绝采样） | 更接近（无拒绝采样） |
| 安全假设 | 格问题（较新） | 哈希函数（最保守） |
| 适用场景 | 通用 | 需要最保守假设、签名大小不敏感 |

**选择建议**：

- 需要小签名、快签名 → ML-DSA。
- 需要最小公钥、最保守的安全假设、能接受大签名与慢签名 → SLH-DSA。
- 两者可以并存（例如证书链中一个用 ML-DSA，根用 SLH-DSA）。

---

## 安全注意事项

- **私钥必须清零**。本库不替你做（没有上下文对象）。用 `aead_secure_zero()`。
- **`ctx` 是域分离**。同一密钥用于多个协议时，`ctx` 必须区分协议。空上下文
  意味着没有域分离。
- **`opt_rand` 全零 = 确定性**。生产环境用 hedged 版本。
- **没有本地参考实现可对比**。正确性依据是官方 FIPS-205 KAT（ACVP 向量）。
- **栈需求**：签名峰值约 32 KiB。比 ML-DSA 的 133 KiB 小得多，但小栈线程仍需
  注意。
- **签名大小不是固定的**：不同参数集差异极大（7.9 KiB 到 29.8 KiB）。协议设计
  必须容纳最大者，或用查询函数动态确定。

---

## 另见

- [`aead_pq_sig.h`](aead_pq_sig.zh.md) — ML-DSA
- [`aead_pq.h`](aead_pq.zh.md) — ML-KEM
- [guide/post-quantum.zh.md](../guide/post-quantum.zh.md) — 用法与安全注意事项
