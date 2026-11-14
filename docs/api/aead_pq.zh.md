# `aead_pq.h` — 后量子 KEM：ML-KEM（FIPS-203）

[English](aead_pq.en.md) | 简体中文

---

## 概述

ML-KEM 只提供 KEM：Encaps() 产生 32 字节共享密钥与一个密文，Decaps() 恢复同一
共享密钥。**把这个密钥喂给对称 AEAD 是调用方的责任**（混合组合器刻意不在范围
内）。

确定性入口点暴露了 FIPS-203 的内部算法（从 (d, z) 做密钥生成、从 m 做封装），
因为 CAVP/NIST KAT 文件正是按这些术语定义的，而且否则无法逐字节检查可复现
向量。

| 算法 id | 说明 |
| --- | --- |
| `AEAD_PQ_KEM_NONE` | 哨兵 |
| `AEAD_PQ_KEM_MLKEM_512` | NIST 安全类别 1 |
| `AEAD_PQ_KEM_MLKEM_768` | 类别 3 |
| `AEAD_PQ_KEM_MLKEM_1024` | 类别 5 |
| `AEAD_PQ_KEM_COUNT` | 哨兵 |

---

## 尺寸查询

```c
size_t      aead_pq_kem_public_key_bytes(aead_pq_kem k);
size_t      aead_pq_kem_secret_key_bytes(aead_pq_kem k);
size_t      aead_pq_kem_ciphertext_bytes(aead_pq_kem k);
size_t      aead_pq_kem_shared_secret_bytes(aead_pq_kem k);  /* 32 */
const char *aead_pq_kem_name(aead_pq_kem k);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | 有效算法时**永不为 0**。静态值来自 FIPS-203 |
| 错误码 | 无。无效算法返回 0（`name` 返回 `"none"`/`"unknown"`） |
| 线程安全 | 是 |
| 常数时间 | 是 |

FIPS-203 的尺寸：

| 参数集 | pk | sk | ct | ss |
| --- | --- | --- | --- | --- |
| ML-KEM-512 | 800 | 1632 | 768 | 32 |
| ML-KEM-768 | 1184 | 2400 | 1088 | 32 |
| ML-KEM-1024 | 1568 | 3168 | 1568 | 32 |

---

## `aead_pq_mlkem_keygen_derand`

```c
aead_status aead_pq_mlkem_keygen_derand(aead_pq_kem k,
                                        const uint8_t d[32],
                                        const uint8_t z[32],
                                        uint8_t *pk, size_t pk_cap,
                                        uint8_t *sk, size_t sk_cap);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `d` — 32 字节密钥生成种子；`z` — 32 字节隐式拒绝种子；`pk`/`sk` — 输出缓冲区，容量必须 ≥ 对应尺寸 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`、`AEAD_ERR_BUFFER_TOO_SMALL` |
| 线程安全 | 是（无上下文，全在调用方栈上） |
| 常数时间 | 否（密钥生成不是安全关键路径；耗时与参数集有关，与种子无关） |

**确定性密钥生成是 KAT 要求**：CAVP 向量按 (d, z) 定义，所以必须能精确复现。
生产环境请用随机化的 `aead_pq_mlkem_keygen`。

---

## `aead_pq_mlkem_keygen`

```c
aead_status aead_pq_mlkem_keygen(aead_pq_kem k,
                                 uint8_t *pk, size_t pk_cap,
                                 uint8_t *sk, size_t sk_cap);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `pk`/`sk` — 输出，容量必须 ≥ 对应尺寸 |
| 返回 | `AEAD_OK`。使用内部 CSPRNG 钩子 |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_INTERNAL`（CSPRNG 失败） |
| 线程安全 | 是 |
| 常数时间 | 否 |

**CSPRNG 钩子**：库不内置 RNG。`src/` 中有一个内部钩子，测试可以替换它；
生产构建需要调用方提供系统熵源（本库默认不提供，这是设计：一个密码库不该
自己猜熵从哪里来）。如果钩子未被填充，本函数返回 `AEAD_ERR_INTERNAL`。

---

## `aead_pq_mlkem_encaps_derand` / `aead_pq_mlkem_encaps`

```c
aead_status aead_pq_mlkem_encaps_derand(aead_pq_kem k,
                                        const uint8_t *pk, size_t pk_len,
                                        const uint8_t m[32],
                                        uint8_t *ct, size_t ct_cap,
                                        uint8_t ss[32]);
aead_status aead_pq_mlkem_encaps(aead_pq_kem k,
                                 const uint8_t *pk, size_t pk_len,
                                 uint8_t *ct, size_t ct_cap,
                                 uint8_t ss[32]);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `pk` — 公钥，`pk_len` 必须等于对应尺寸；`m` — 32 字节确定性封装消息（仅 `_derand`）；`ct` — 密文输出；`ss` — 32 字节共享密钥输出 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_INTERNAL`（随机化版本的 CSPRNG 失败） |
| 线程安全 | 是 |
| 常数时间 | 封装是常数时间（只依赖公钥） |

---

## `aead_pq_mlkem_decaps`

```c
aead_status aead_pq_mlkem_decaps(aead_pq_kem k,
                                 const uint8_t *ct, size_t ct_len,
                                 const uint8_t *sk, size_t sk_len,
                                 uint8_t ss[32]);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `ct` — 密文，`ct_len` 必须等于对应尺寸；`sk` — 私钥；`ss` — 32 字节共享密钥输出 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`、`AEAD_ERR_BUFFER_TOO_SMALL` |
| **无效密文** | **必须返回 `AEAD_OK` 并写入隐式拒绝共享密钥**（FIPS-203 7.3），**不是错误** |
| 线程安全 | 是 |
| 常数时间 | **是**。隐式拒绝正是为了让耗时与密文有效性无关 |

### 为什么无效密文不报错

返回错误会泄露"该密文是否有效"。攻击者可以构造候选密文并观察错误码，从而
恢复关于私钥的信息。FIPS-203 因此规定隐式拒绝：解密照常进行，标签校验失败时
输出一个伪随机密钥而不是错误。

调用方的正确用法是：拿 `ss` 去初始化 AEAD，然后解密。如果密文无效，`ss` 是
错的，AEAD 认证会失败——这是**唯一**应该暴露给对端的信号，而且它不区分
"密文无效"与"消息被篡改"。

---

## 安全注意事项

- **没有混合组合器**。ML-KEM 只给你一个共享密钥。把经典 ECDH 与 ML-KEM 的
  输出组合起来（例如 HKDF 两者）是调用方的工作，本库刻意不代劳，因为组合器
  的正确性取决于协议上下文。
- **没有本地参考实现可对比**。正确性依据是官方 FIPS KAT
  （`post-quantum-cryptography/KAT`）。这意味着：一个只在自洽性测试（encaps
  然后 decaps 得到相同密钥）上通过的实现可能仍然完全错误。
- **未做 Montgomery/Barrett 优化**。实测比优化实现慢约 2 倍。
- **私钥必须清零**。本库不替你做（没有上下文对象可以自动清零）。用
  `aead_secure_zero()` 显式清零。

---

## 性能

本机实测（TSC 周期，中位数）：

| 参数集 | keygen | encaps | decaps |
| --- | --- | --- | --- |
| ML-KEM-512 | 85 850 | 107 025 | 146 025 |
| ML-KEM-768 | 159 475 | 137 225 | 177 874 |
| ML-KEM-1024 | 192 525 | 202 050 | 254 100 |

多次运行的波动可达 ±20%（本机负载影响），所以这些数字是数量级参考，不是
精确基准。

**未做 Montgomery/Barrett 优化**，所以比优化实现（如 liboqs 的 AVX2 版本）
慢约 2 倍。这是一个已知的、刻意的取舍：先保证正确性与常数时间，再优化。

---

## 另见

- [`aead_pq_sig.h`](aead_pq_sig.zh.md) — ML-DSA 签名
- [guide/post-quantum.zh.md](../guide/post-quantum.zh.md) — 用法与安全注意事项
- [performance.md](../performance.md) — 完整性能数据
