# 后量子：ML-KEM 与 ML-DSA / Post-quantum: ML-KEM and ML-DSA

简体中文 | [English](post-quantum.en.md)

---

## 概述

| 算法 | 标准 | 用途 | 头文件 |
| --- | --- | --- | --- |
| ML-KEM-512/768/1024 | FIPS-203 | 密钥封装（KEM） | `aead_pq.h` |
| ML-DSA-44/65/87 | FIPS-204 | 数字签名 | `aead_pq_sig.h` |

**两者都没有上下文对象。** 每次调用在调用方栈上运行，输出长度由调用方提供。

---

## ML-KEM：密钥封装

### 完整往返

```c
#include <aead/aead.h>
#include <aead/aead_pq.h>

enum { PK = 1184, SK = 2400, CT = 1088, SS = 32 };  /* ML-KEM-768 */
uint8_t pk[PK], sk[SK], ct[CT], ss_send[SS], ss_recv[SS];

/* 接收方生成密钥对 */
aead_pq_mlkem_keygen(AEAD_PQ_KEM_MLKEM_768, pk, sizeof(pk), sk, sizeof(sk));

/* 发送方封装：得到 (密文, 共享密钥) */
aead_pq_mlkem_encaps(AEAD_PQ_KEM_MLKEM_768, pk, sizeof(pk), ct, sizeof(ct),
                     ss_send);

/* 接收方解封装：得到同一共享密钥 */
aead_pq_mlkem_decaps(AEAD_PQ_KEM_MLKEM_768, ct, sizeof(ct), sk, sizeof(sk),
                     ss_recv);

assert(memcmp(ss_send, ss_recv, SS) == 0);

/* 用完清零私钥（库不会替你清） */
aead_secure_zero(sk, sizeof(sk));
```

可编译示例：`docs/snippets/snippet_pq.c`。

### 尺寸

| 参数集 | pk | sk | ct | ss |
| --- | --- | --- | --- | --- |
| ML-KEM-512 | 800 | 1632 | 768 | 32 |
| ML-KEM-768 | 1184 | 2400 | 1088 | 32 |
| ML-KEM-1024 | 1568 | 3168 | 1568 | 32 |

用 `aead_pq_kem_public_key_bytes()` 等函数查询，不要硬编码。

### 关键：无效密文不是错误

```c
/* 攻击者篡改密文 */
ct[0] ^= 0x01;

st = aead_pq_mlkem_decaps(AEAD_PQ_KEM_MLKEM_768, ct, sizeof(ct), sk, sizeof(sk),
                          ss_recv);
assert(st == AEAD_OK);   /* 不是错误！ */
/* ss_recv 现在是一个伪随机密钥，与 ss_send 不同 */
```

**为什么**：返回错误会泄露"该密文是否有效"。攻击者可以构造候选密文并观察错误
码，从而恢复关于私钥的信息。FIPS-203 7.3 因此规定**隐式拒绝**：解密照常进行，
校验失败时输出一个伪随机密钥而不是错误。

### 正确用法

```c
uint8_t ss[32];
aead_pq_mlkem_decaps(AEAD_PQ_KEM_MLKEM_768, ct, sizeof(ct), sk, sizeof(sk), ss);

/* 把 ss 喂给 AEAD */
aead_key key;
aead_key_init(&key, AEAD_CIPHER_AES_256, ss, 32);   /* 或用 HKDF 派生 */

/* 解密。如果密文无效，ss 是错的，AEAD 认证失败。 */
st = aead_gcm_open(&key, nonce, 12, aad, aad_len, ct_msg, ct_msg_len,
                   pt, pt_cap, tag, 16);
if (st == AEAD_ERR_AUTH_FAILED) {
    /* 这是唯一应该暴露给对端的信号，且它不区分
     * "KEM 密文无效" 与 "消息被篡改"。 */
}

aead_secure_zero(ss, sizeof(ss));
aead_key_clear(&key);
```

### 确定性入口点（KAT 用）

```c
uint8_t d[32], z[32], m[32];
aead_pq_mlkem_keygen_derand(AEAD_PQ_KEM_MLKEM_768, d, z, pk, sizeof(pk), sk,
                            sizeof(sk));
aead_pq_mlkem_encaps_derand(AEAD_PQ_KEM_MLKEM_768, pk, sizeof(pk), m,
                            ct, sizeof(ct), ss);
```

**仅用于 KAT 复现。** 生产环境用随机化版本。`d`、`z`、`m` 来自 CAVP 向量文件。

---

## ML-DSA：签名

### 完整往返

```c
#include <aead/aead.h>
#include <aead/aead_pq_sig.h>

enum { PK = 1952, SK = 4032, SIG = 3309 };  /* ML-DSA-65 */
uint8_t pk[PK], sk[SK], sig[SIG];
uint8_t message[32] = { /* ... */ };
size_t sig_len = 0;

aead_pq_mldsa_keygen(AEAD_PQ_SIG_MLDSA_65, pk, sizeof(pk), sk, sizeof(sk));

/* hedged 签名（推荐） */
aead_pq_mldsa_sign(AEAD_PQ_SIG_MLDSA_65, sk, sizeof(sk), message,
                   sizeof(message), NULL, 0, sig, sizeof(sig), &sig_len);

/* 验证 */
aead_status st = aead_pq_mldsa_verify(AEAD_PQ_SIG_MLDSA_65, pk, sizeof(pk),
                                      message, sizeof(message), NULL, 0, sig,
                                      sig_len);
assert(st == AEAD_OK);

/* 篡改消息 */
message[0] ^= 0x01;
st = aead_pq_mldsa_verify(AEAD_PQ_SIG_MLDSA_65, pk, sizeof(pk), message,
                          sizeof(message), NULL, 0, sig, sig_len);
assert(st == AEAD_ERR_AUTH_FAILED);   /* 不是结构错误 */

aead_secure_zero(sk, sizeof(sk));
```

可编译示例：`docs/snippets/snippet_pq.c`。

### 尺寸

| 参数集 | pk | sk | sig |
| --- | --- | --- | --- |
| ML-DSA-44 | 1312 | 2560 | 2420 |
| ML-DSA-65 | 1952 | 4032 | 3309 |
| ML-DSA-87 | 2592 | 4896 | 4627 |

### 无效签名是 `AEAD_ERR_AUTH_FAILED`

```c
st = aead_pq_mldsa_verify(...);
if (st == AEAD_ERR_AUTH_FAILED) {
    /* 签名无效：不匹配的 challenge、越界的 z、畸形的 hint 编码，全都是这一个码。 */
}
```

**不要细分。** 细分会给出一个旁路信道，让攻击者试探签名的哪一部分有问题。

### hedged vs 确定性

| 模式 | 函数 | 用途 |
| --- | --- | --- |
| hedged（推荐） | `aead_pq_mldsa_sign` | 生产。同一消息两次签名产生不同输出，抗侧信道与故障注入 |
| 确定性 | `aead_pq_mldsa_sign_derand` 配全零 `rnd` | 可复现测试向量 |

### `ctx` 是域分离

```c
/* 同一密钥用于两个协议：用 ctx 区分 */
aead_pq_mldsa_sign(a, sk, sk_len, msg, msg_len,
                   (const uint8_t *)"protocol-A", 10, sig, sig_cap, &sig_len);

aead_pq_mldsa_sign(a, sk, sk_len, msg, msg_len,
                   (const uint8_t *)"protocol-B", 10, sig, sig_cap, &sig_len);
```

`ctx_len` 最多 255。空上下文意味着**没有**域分离。

### HashML-DSA（预哈希）

```c
/* 消息很大时：先哈希再签，不必把整条消息装进内存 */
aead_pq_mldsa_hash_sign(AEAD_PQ_SIG_MLDSA_65, sk, sk_len, msg, msg_len,
                        ctx, ctx_len, sig, sig_cap, &sig_len);
aead_pq_mldsa_hash_verify(AEAD_PQ_SIG_MLDSA_65, pk, pk_len, msg, msg_len,
                          ctx, ctx_len, sig, sig_len);
```

**不要混用**：纯 ML-DSA 与 HashML-DSA 的签名不可互验。

### 栈需求

| 参数集 | keygen | sign | verify |
| --- | --- | --- | --- |
| ML-DSA-44 | ~40 KiB | ~50 KiB | ~40 KiB |
| ML-DSA-65 | ~60 KiB | ~80 KiB | ~60 KiB |
| ML-DSA-87 | ~105 KiB | **~133 KiB** | ~100 KiB |

默认 Linux 线程栈通常 8 MiB，够用。**嵌入式或自定义小栈线程必须显式加大。**

---

## 安全注意事项（必读）

### 1. 没有混合组合器

ML-KEM 只给你一个共享密钥。把经典 ECDH 与 ML-KEM 的输出组合起来
（例如 `HKDF(ecdh_secret || mlkem_secret)`）是**调用方的工作**。

本库刻意不代劳，因为组合器的正确性取决于协议上下文（谁是发送方、谁的密钥、
是否包含 transcript hash 等）。一个"通用"组合器很容易在具体协议里出错。

### 2. 没有本地参考实现可对比

正确性依据是官方 FIPS KAT（`post-quantum-cryptography/KAT`）。

**这意味着什么**：一个只在自洽性测试（encaps 然后 decaps 得到相同密钥）上
通过的实现**可能仍然完全错误**——它可能和任何其他实现都不互通。本库的 KAT
测试是逐字节对照 NIST 向量，这是唯一的正确性证据。

### 3. 未做 Montgomery/Barrett 优化

实测比优化实现（如 liboqs 的 AVX2 版本）慢约 2 倍。这是一个已知的、刻意的
取舍：先保证正确性与常数时间，再优化。

### 4. 私钥必须清零

本库不替你做（没有上下文对象可以自动清零）：

```c
aead_secure_zero(sk, sizeof(sk));
```

### 5. ML-DSA 签名不是常数时间

拒绝采样循环依赖秘密值。如果威胁模型包含本地时序攻击者且签名私钥在攻击者
可触发的路径上，这个方案不合适。

验证是常数时间的（没有秘密）。

### 6. 没有内置 CSPRNG

随机化的 `keygen` / `encaps` / `sign` 使用内部 CSPRNG 钩子。**库不内置 RNG**：
一个密码库不该自己猜熵从哪里来。生产构建需要调用方提供系统熵源。

如果钩子未被填充，这些函数返回 `AEAD_ERR_INTERNAL`。

---

## 性能

本机实测（TSC 周期，中位数，波动可达 ±20%）：

### ML-KEM

| 参数集 | keygen | encaps | decaps |
| --- | --- | --- | --- |
| ML-KEM-512 | 85 850 | 107 025 | 146 025 |
| ML-KEM-768 | 159 475 | 137 225 | 177 874 |
| ML-KEM-1024 | 192 525 | 202 050 | 254 100 |

### ML-DSA

| 参数集 | keygen | sign | verify |
| --- | --- | --- | --- |
| ML-DSA-44 | 188 700 | 443 875 | 190 150 |
| ML-DSA-65 | 316 825 | 648 100 | 468 925 |
| ML-DSA-87 | 759 775 | 799 600 | 523 075 |

---

## 另见

- [`aead_pq.h`](../api/aead_pq.zh.md) — ML-KEM 完整参考
- [`aead_pq_sig.h`](../api/aead_pq_sig.zh.md) — ML-DSA 完整参考
- [security.zh.md](security.zh.md) — 安全模型
- [performance.md](../performance.md) — 完整性能数据
- `docs/snippets/snippet_pq.c` — 可编译示例
