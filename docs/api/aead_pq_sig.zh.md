# `aead_pq_sig.h` — 后量子签名：ML-DSA（FIPS-204）

[English](aead_pq_sig.en.md) | 简体中文

---

## 函数与常量

ML-DSA 是从 CRYSTALS-Dilithium 派生的模格签名方案。密钥生成从 32 字节种子
确定性派生，签名提供确定性（`rnd = 0^32`）与 hedged（`rnd` 来自 CSPRNG）两种
变体，验证是确定性的。

确定性入口点被暴露，因为 CAVP/NIST KAT 文件按内部算法（FIPS-204 算法 6/7/8）
定义，而且否则无法测试逐字节可复现性。

**签名不是常数时间**：拒绝采样循环依赖秘密值。验证对秘密密钥是常数时间的
（没有秘密密钥），并且拒绝畸形签名时不会通过不同的错误码泄露原因。

**内存**：不分配，也没有上下文对象。每次调用在调用方栈上运行；峰值需求约为
签名 133 KiB、密钥生成 105 KiB、验证 100 KiB（用 `-fstack-usage` 在 ML-DSA-87
测得）。栈较小的线程必须相应地调整栈大小。

| 算法 id | 说明 |
| --- | --- |
| `AEAD_PQ_SIG_NONE` | 哨兵 |
| `AEAD_PQ_SIG_MLDSA_44` | NIST 类别 2 |
| `AEAD_PQ_SIG_MLDSA_65` | 类别 3 |
| `AEAD_PQ_SIG_MLDSA_87` | 类别 5 |
| `AEAD_PQ_SIG_COUNT` | 哨兵 |

---

## 尺寸查询

```c
size_t      aead_pq_sig_public_key_bytes(aead_pq_sig_alg a);
size_t      aead_pq_sig_secret_key_bytes(aead_pq_sig_alg a);
size_t      aead_pq_sig_signature_bytes(aead_pq_sig_alg a);
const char *aead_pq_sig_name(aead_pq_sig_alg a);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | 有效算法时**永不为 0**。静态值来自 FIPS-204 |
| 错误码 | 无。无效算法返回 0 |
| 线程安全 | 是 |
| 常数时间 | 是 |

FIPS-204 的尺寸：

| 参数集 | pk | sk | sig |
| --- | --- | --- | --- |
| ML-DSA-44 | 1312 | 2560 | 2420 |
| ML-DSA-65 | 1952 | 4032 | 3309 |
| ML-DSA-87 | 2592 | 4896 | 4627 |

---

## `aead_pq_mldsa_keygen_derand`

```c
aead_status aead_pq_mldsa_keygen_derand(aead_pq_sig_alg a,
                                        const uint8_t xi[32],
                                        uint8_t *pk, size_t pk_cap,
                                        uint8_t *sk, size_t sk_cap);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `xi` — 32 字节种子（FIPS-204 算法 6：`H(xi || k || l, 128)`）；`pk`/`sk` — 输出 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`、`AEAD_ERR_BUFFER_TOO_SMALL` |
| 线程安全 | 是（无上下文） |
| 常数时间 | 否 |

---

## `aead_pq_mldsa_keygen`

```c
aead_status aead_pq_mldsa_keygen(aead_pq_sig_alg a,
                                 uint8_t *pk, size_t pk_cap,
                                 uint8_t *sk, size_t sk_cap);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | `AEAD_OK`。使用内部 CSPRNG 钩子 |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_INTERNAL`（CSPRNG 失败） |
| 线程安全 | 是 |
| 常数时间 | 否 |

---

## `aead_pq_mldsa_sign_derand`

```c
aead_status aead_pq_mldsa_sign_derand(aead_pq_sig_alg a,
                                      const uint8_t *sk, size_t sk_len,
                                      const uint8_t *msg, size_t msg_len,
                                      const uint8_t *ctx, size_t ctx_len,
                                      const uint8_t rnd[32],
                                      uint8_t *sig, size_t sig_cap,
                                      size_t *sig_len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `sk` — 私钥；`msg` — 待签消息；`ctx` — 域分离上下文，`ctx_len == 0` 时可为 NULL，`ctx_len` 最多 255；`rnd` — 32 字节随机性（FIPS-204 算法 7 第 7 行）。**确定性模式传全零**，hedged 模式传随机字节；`sig` — 输出；`sig_len` — 输出签名长度 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`（`ctx_len > 255`）、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_INTERNAL`（拒绝采样达到上限） |
| **`AEAD_ERR_INTERNAL` 的含义** | 拒绝采样循环是有界的（FIPS-204 附录 C 允许有限上界）。若达到上界则返回 `AEAD_ERR_INTERNAL` 且不写任何东西。**实践中不可达**：每次迭代接受率是几个百分点，所以 1000 次迭代失败的概率远低于 2^-1000。它被报告为内部失败而不是调用方错误 |
| 线程安全 | 是（无上下文，全在栈上） |
| 常数时间 | **否**。拒绝采样循环依赖秘密值 |

---

## `aead_pq_mldsa_sign`

```c
aead_status aead_pq_mldsa_sign(aead_pq_sig_alg a,
                               const uint8_t *sk, size_t sk_len,
                               const uint8_t *msg, size_t msg_len,
                               const uint8_t *ctx, size_t ctx_len,
                               uint8_t *sig, size_t sig_cap,
                               size_t *sig_len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | 同上，但 `rnd` 由内部 CSPRNG 钩子新鲜生成（hedged 模式） |
| 返回 | `AEAD_OK` |
| 错误码 | 同上，外加 `AEAD_ERR_INTERNAL`（CSPRNG 失败） |
| 线程安全 | 是 |
| 常数时间 | **否** |

**hedged 与确定性的选择**：hedged 模式（本函数）在侧信道与故障注入攻击下更
鲁棒，因为同一消息两次签名产生不同输出。确定性模式（`_derand` 配全零 `rnd`）
在需要可复现测试向量时使用。生产环境推荐 hedged。

---

## `aead_pq_mldsa_verify`

```c
aead_status aead_pq_mldsa_verify(aead_pq_sig_alg a,
                                 const uint8_t *pk, size_t pk_len,
                                 const uint8_t *msg, size_t msg_len,
                                 const uint8_t *ctx, size_t ctx_len,
                                 const uint8_t *sig, size_t sig_len);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `pk` — 公钥；`msg` — 消息；`ctx` — 上下文；`sig` — 待验证签名 |
| 返回 | 签名有效时 `AEAD_OK` |
| 错误码 | **`AEAD_ERR_AUTH_FAILED`**（签名无效，包括畸形的 hint 编码、越界的 z、不匹配的 challenge）、`AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`（长度错误） |
| **关键区分** | **无效签名是 `AEAD_ERR_AUTH_FAILED`，不是结构错误。** 封装层不得把它转成异常以外的语义 |
| 线程安全 | 是 |
| 常数时间 | 是（相对秘密密钥；这里没有秘密） |

**为什么错误码不细分**：不匹配的 challenge、越界的 z、畸形的 hint 编码全部
返回同一个 `AEAD_ERR_AUTH_FAILED`。细分会给出一个旁路信道，让攻击者能试探
签名的哪一部分有问题。

---

## HashML-DSA（预哈希变体）

```c
aead_status aead_pq_mldsa_hash_sign_derand(aead_pq_sig_alg a,
                                           const uint8_t *sk, size_t sk_len,
                                           const uint8_t *msg, size_t msg_len,
                                           const uint8_t *ctx, size_t ctx_len,
                                           const uint8_t rnd[32],
                                           uint8_t *sig, size_t sig_cap,
                                           size_t *sig_len);
aead_status aead_pq_mldsa_hash_sign(aead_pq_sig_alg a,
                                    const uint8_t *sk, size_t sk_len,
                                    const uint8_t *msg, size_t msg_len,
                                    const uint8_t *ctx, size_t ctx_len,
                                    uint8_t *sig, size_t sig_cap,
                                    size_t *sig_len);
aead_status aead_pq_mldsa_hash_verify(aead_pq_sig_alg a,
                                      const uint8_t *pk, size_t pk_len,
                                      const uint8_t *msg, size_t msg_len,
                                      const uint8_t *ctx, size_t ctx_len,
                                      const uint8_t *sig, size_t sig_len);
```

FIPS-204 算法 4/5：消息在签名前先用算法的 OID 标识哈希（44 用 SHA-256，65 用
SHA-384，87 用 SHA-512）哈希。参数列表与纯变体相同；只有格式化消息 M' 不同。

| 项目 | 说明 |
| --- | --- |
| 返回 | `AEAD_OK` |
| 错误码 | 与对应的纯变体相同 |
| 线程安全 | 是 |
| 常数时间 | 签名否，验证是 |

**用途**：当消息很大、需要流式哈希后再签名时（预哈希让你不必把整条消息装进
内存）。**不要**把纯 ML-DSA 与 HashML-DSA 混用：两者的签名不可互验。

---

## 安全注意事项

- **签名不是常数时间**。如果你的威胁模型包含本地时序攻击者，且签名私钥在
  攻击者可触发的路径上，这个方案不合适（这也是所有基于拒绝采样的格签名的
  共同性质）。
- **栈需求**：ML-DSA-87 签名峰值约 133 KiB。默认线程栈在 Linux 上通常是
  8 MiB，够用；但嵌入式或自定义小栈线程必须显式加大。
- **私钥必须清零**。本库不替你做。用 `aead_secure_zero()`。
- **`ctx` 是域分离**。同一个密钥用于多个协议时，`ctx` 必须区分协议。为空
  上下文意味着没有域分离。
- **没有本地参考实现可对比**。正确性依据是官方 FIPS KAT。

---

## 性能

本机实测（TSC 周期，中位数）：

| 参数集 | keygen | sign | verify |
| --- | --- | --- | --- |
| ML-DSA-44 | 188 700 | 443 875 | 190 150 |
| ML-DSA-65 | 316 825 | 648 100 | 468 925 |
| ML-DSA-87 | 759 775 | 799 600 | 523 075 |

波动可达 ±20%。**未做 Montgomery/Barrett 优化**，比优化实现慢约 2 倍。

---

## 另见

- [`aead_pq.h`](aead_pq.zh.md) — ML-KEM
- [guide/post-quantum.zh.md](../guide/post-quantum.zh.md) — 用法与安全注意事项
- [performance.md](../performance.md) — 完整性能数据
