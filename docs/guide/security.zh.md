# 安全模型 / Security model

简体中文 | [English](security.en.md)

---

## 本库不做什么

明确列出边界，比列出特性更重要。

| 本库**不**做 | 为什么 | 谁应该做 |
| --- | --- | --- |
| 检测弱密钥 | 需要一张弱密钥表，且"弱"依赖算法与场景 | 调用方 / 上层协议 |
| 检测 nonce 重用 | 库是**无状态的**，无法记住已用过的 nonce | 调用方 |
| 追踪每密钥用量（OCB 的 2^48 分组预算） | 同上 | 调用方 |
| 提供随机数 | 一个密码库不该猜熵从哪里来 | 调用方（系统 CSPRNG） |
| 提供混合组合器（ECDH + ML-KEM） | 组合器的正确性依赖协议上下文 | 调用方 |
| 加密后清零明文缓冲区 | 缓冲区是调用方的 | 调用方 |
| 防止调用方在 `final` 之前消费流式解密输出 | 无法阻止 | 调用方（或改用一次性 API） |

**这些不是缺陷，是设计。** 一个声称"自动帮你检测 nonce 重用"的库要么需要
全局状态（破坏线程安全与确定性），要么在撒谎。

---

## 常数时间保证

### 常数时间的操作

| 操作 | 保证 |
| --- | --- |
| `aead_ct_memcmp` | 运行时间只依赖 `len` |
| `aead_secure_zero` | volatile 存储，不可被优化器消除 |
| AEAD 标签验证 | 常数时间比较 |
| AES（所有路径） | **便携路径无表**（M73 约束），所有后端常数时间 |
| ChaCha20 / Poly1305 | 常数时间 |
| PKCS#7 填充验证 | 对填充内容常数时间 |
| XTS 密钥相等性检查 | 常数时间 |
| ML-KEM decaps | 常数时间（隐式拒绝） |
| ML-DSA verify | 常数时间（无秘密） |

### 这些保证是如何验证的

测试能够触及的两条保证 —— `aead_ct_memcmp` 与 `aead_pkcs7_unpad` —— 是**实测**的,不是断言的。
`tests/modes/test_constant_time.c` 交替测量两类输入,并用 Welch t 检验比较(dudect 方法);
`|t| < 4.5` 表示两个分布不可区分。该文件带有负控制 —— 一个提前退出的比较,**必须**被判定为泄漏
—— 因为一个坏掉的测量框架给出的"未检出泄漏",与一个通过的测试看起来完全一样。

范围必须说清楚:本测试检出的是**依赖分支的**泄漏,也正是上面那些源码级保证所针对的;它**不是**
针对跨核缓存时序攻击的证据 —— 那需要受害者的缓存行在两次测量之间被逐出,在单进程内无法可靠触发。
此外,统计检验只能"未能检出"泄漏,永远不能证明泄漏不存在。

### 不是常数时间的操作

| 操作 | 原因 | 影响 |
| --- | --- | --- |
| **SM4 便携路径** | 查表 S-box | 缓存时序攻击可观察 |
| **SM4 AES-NI/AVX2/VAES/AVX-512 路径** | 同样走查表 | 同上 |
| **SM4 GFNI 路径** | `vgf2p8affineqb` 在寄存器里做 S-box | **常数时间** |
| **SM4 AArch64 SM4E 路径** | 硬件指令 | **常数时间** |
| **ML-DSA 签名** | 拒绝采样循环依赖秘密值 | 本地时序攻击可观察 |
| 摘要函数 | 输入长度影响耗时（这是正常的） | 长度不是秘密 |

### SM4 的常数时间要求

```c
/* 检查实际用的后端 */
aead_key k;
aead_key_init(&k, AEAD_CIPHER_SM4, key_bytes, 16);

aead_backend b = aead_key_backend(&k);
if (b != AEAD_BACKEND_GFNI && b != AEAD_BACKEND_NEON) {
    /* 当前路径非常数时间 */
}

/* 强制常数时间后端（不可用时报错，不静默回退） */
if (aead_backend_force(AEAD_BACKEND_GFNI) != AEAD_OK) {
    /* 本 CPU 没有 GFNI：要么接受非常数时间，要么不用 SM4 */
}
```

**AES 没有这个问题**：便携路径无表，所有后端常数时间。

---

## 敏感数据清零

### 自动清零

| 对象 | 何时清零 |
| --- | --- |
| `aead::key`（C++） | 析构时（`clear()` + volatile 循环） |
| `aead::siv_key` | 同上 |
| `aead::hash` / `shake` / `mac` / `kdf` | 同上 |
| `aead::aead_stream` | 同上 |
| 流式上下文 | 同上 |
| 失败的一次性解密 `out` 缓冲区 | 返回 `AEAD_ERR_AUTH_FAILED` 时清零整个 `out_cap` |
| HKDF 的 PRK（`aead_hkdf_sha256`） | 函数内部清零 |

### 需要调用方清零

| 对象 | 说明 |
| --- | --- |
| C 的 `aead_key` | 必须显式 `aead_key_clear()` |
| C 的 `aead_siv_key` | 必须显式 `aead_siv_key_clear()` |
| C 的所有流式上下文 | 必须显式 `*_clear()` |
| 明文缓冲区 | 本库不清（它是你的） |
| ML-KEM / ML-DSA 的私钥 | 本库不清（没有上下文对象） |
| ML-KEM 的共享密钥 | 本库不清 |
| `aead_poly1305` 的密钥 | 本库不清 |

```c
aead_secure_zero(sk, sizeof(sk));       /* ML-KEM / ML-DSA 私钥 */
aead_secure_zero(ss, sizeof(ss));       /* ML-KEM 共享密钥 */
aead_secure_zero(plaintext, pt_len);    /* 明文 */
aead_key_clear(&key);                   /* C 的密钥上下文 */
```

### `aead_secure_zero` 的保证

```c
void aead_secure_zero(void *ptr, size_t len);
```

使用 **volatile 存储**，优化器无法消除。这就是为什么不能直接用 `memset`：
一个后续不再读取的缓冲区，`memset` 会被优化器删除。

`NULL` + `0` 是空操作。

---

## 失败语义

### 一次性解密失败

```c
st = aead_gcm_open(&key, nonce, 12, NULL, 0, ct, ct_len, out, out_cap, tag, 16);
```

| 错误 | `out` 状态 |
| --- | --- |
| `AEAD_ERR_AUTH_FAILED` | **整个 `out[0..out_cap)` 被清零** |
| 任何其他错误 | **`out` 完全没被碰过**（所有验证在第一次写入之前） |

**为什么清零 `out_cap` 而不是 `in_len`**：同一缓冲区里可能有上一次操作残留的
明文，观察者可能恢复它。

### 流式解密失败

```c
s.update(ct, n, out, out_cap, &produced);   /* out 里有暂定明文 */
st = s.final_decrypt(out, out_cap, &produced, tag, 16);
if (st != AEAD_OK) {
    /* 必须丢弃之前所有 update 的输出 */
    aead_secure_zero(recovered, recovered_len);
}
```

流式解密**无法**清零已经输出的内容。`final_decrypt` 只清零**本次调用**写入的
尾随字节。

### 两遍安全解密法

当明文在失败时绝不能可观察：

```c
/* 第一遍：只验证标签 */
aead_aead_params p = { 0 };
p.mode = AEAD_MODE_GCM;
p.key = &key;
p.nonce = nonce;
p.nonce_len = 12;
p.in = ct;
p.in_len = ct_len;
p.tag = tag;
p.tag_len = 16;
p.flags = AEAD_FLAG_VERIFY_ONLY;    /* out = NULL, out_cap = 0 */

st = aead_open(&p);
if (st != AEAD_OK) {
    return;    /* 明文从未被写过 */
}

/* 第二遍：标签已确认，安全地解密 */
p.flags = AEAD_FLAG_NONE;
p.out = plaintext;
p.out_cap = pt_cap;
st = aead_open(&p);
```

可编译示例：`docs/snippets/snippet_security.c`。

**代价**：两遍（GCM 下约 2x 时间）。**收益**：明文在认证失败时绝不出现。

### 错误码不可细分

| 情形 | 错误码 |
| --- | --- |
| AEAD 标签不匹配 | `AEAD_ERR_AUTH_FAILED` |
| AAD 被篡改 | `AEAD_ERR_AUTH_FAILED` |
| 密文被篡改 | `AEAD_ERR_AUTH_FAILED` |
| PKCS#7 填充错误 | `AEAD_ERR_AUTH_FAILED` |
| HMAC 不匹配 | `AEAD_ERR_AUTH_FAILED` |
| Poly1305 不匹配 | `AEAD_ERR_AUTH_FAILED` |
| ML-DSA 签名无效 | `AEAD_ERR_AUTH_FAILED` |

**这是有意的**。细分会给出一个旁路信道。特别是 PKCS#7 填充错误与 MAC 失败用
同一个码，正是为了避免填充 oracle。

---

## 每个模式的认证语义

| 模式 | 机密性 | 真实性 | 确定性 | 备注 |
| --- | --- | --- | --- | --- |
| GCM | 是 | 是 | 否 | nonce **绝不**可重用 |
| CCM | 是 | 是 | 否 | 长度必须事先给出 |
| EAX | 是 | 是 | 否 | |
| OCB | 是 | 是 | 否 | 每密钥 2^48 分组预算（调用方负责） |
| SIV | 是 | 是 | **是** | nonce 重用只影响相同消息的机密性 |
| GCM-SIV | 是 | 是 | **是** | nonce 恰好 12 字节 |
| ChaCha20-Poly1305 | 是 | 是 | 否 | nonce 恰好 12 字节 |
| XChaCha20-Poly1305 | 是 | 是 | 否 | nonce 恰好 24 字节，随机 nonce 安全 |
| **XTS** | 是 | **否** | — | **修改后密文静默解出修改后明文** |
| CBC/CTR/OFB/CFB | 是 | **否** | — | 无认证 |
| ECB | **否** | 否 | — | 相同明文块产生相同密文块 |

### XTS 没有认证

```c
/* 攻击者翻转密文的一个 bit */
ct[100] ^= 0x01;

/* 解密成功，明文对应 bit 也翻转了。没有任何错误。 */
st = aead_xts_decrypt_unit(&k1, &k2, idx, 0, ct, len, pt, len);
assert(st == AEAD_OK);
```

**在需要完整性的地方不要用 XTS。** XTS 的设计目标是磁盘加密（扇区级），
那里完整性由上层（例如 dm-integrity）负责。

### SIV 的确定性

```c
/* 同一密钥、同一明文、同一 AAD：两次加密得到相同密文与标签 */
aead_siv_seal(&sk, nonce, nlen, aad, alen, pt, pt_len, ct1, len, tag1, 16);
aead_siv_seal(&sk, nonce, nlen, aad, alen, pt, pt_len, ct2, len, tag2, 16);
assert(memcmp(ct1, ct2, pt_len) == 0);
assert(memcmp(tag1, tag2, 16) == 0);
```

**影响**：观察者能看出"这两条消息相同"。**不影响**：真实性（伪造仍然需要
密钥）。

**这就是为什么当 nonce 唯一性无法保证时，SIV 是推荐构造。**

---

## 一次性密钥规则（Poly1305）

Poly1305 的安全性完全依赖"一个密钥只认证一条消息"。用同一密钥认证两条消息会
泄露足够信息来伪造任意消息的标签。

本库在结构上强制（`final` 之后 `update` 返回 `AEAD_ERR_STATE`），但**不阻止**
你用同一密钥字节重新 init。

**在 ChaCha20-Poly1305 中这不是问题**：Poly1305 密钥由 ChaCha20 密钥流的前
32 字节派生，每条消息 nonce 不同，所以密钥自然唯一。

---

## ABI 安全

```c
if (aead_check_abi() != AEAD_OK) {
    /* 头文件与库版本不匹配 */
    return 1;
}
```

**在 `main()` 中调用一次，在分配任何上下文之前。** 这是发现版本不匹配的唯一
手段。否则这类错误会以内存破坏的形式出现。

每个上下文在头部记录 `AEAD_ABI_VERSION`，所以不匹配会得到
`AEAD_ERR_ABI_MISMATCH` 而不是越界读取。

---

## 上下文损坏检测

每个上下文头部有 magic 与 kind：

```c
aead_key k;
/* 未初始化 */
aead_aes_encrypt_block(&k, in, out);    /* AEAD_ERR_CTX_CORRUPT，不是崩溃 */
```

- `AEAD_ERR_CTX_CORRUPT`（-17）：magic/kind 不匹配
- `AEAD_ERR_ABI_MISMATCH`（-18）：ABI 版本不同
- `AEAD_ERR_STATE`（-4）：上下文有效但状态不对（例如用 SM4 密钥调 AES）

**这三者不同**。把 `CTX_CORRUPT` 与 `STATE` 混淆会导致错误的诊断。

---

## 没有静默回退

```c
/* CPU 不支持 AVX-512 */
st = aead_backend_force(AEAD_BACKEND_AVX512);
assert(st == AEAD_ERR_BACKEND_UNAVAILABLE);    /* 不是"回退到 soft" */
```

静默回退会让一个安全假设（"我在常数时间路径上"）静默失效。所以强制一个不可用
的后端是错误。

---

## 检查清单

在把本库投入生产前：

- [ ] 在 `main()` 中调用 `aead_check_abi()`
- [ ] 有明确的 nonce 生成策略（GCM 用计数器或 96 位随机；ChaCha20 用 96 位随机；XChaCha20 可用 192 位随机）
- [ ] SIV/GCM-SIV 用于 nonce 唯一性无法保证的场景
- [ ] 不在需要完整性的地方用 XTS / CBC / CTR / OFB / CFB / ECB
- [ ] 流式解密在 `final` 之前不消费输出，或改用两遍法
- [ ] 所有私钥、共享密钥、明文缓冲区显式清零
- [ ] SM4 的常数时间要求已确认（GFNI / NEON），或已接受非常数时间
- [ ] ML-DSA 的栈需求已满足（≥133 KiB）
- [ ] ML-KEM 的共享密钥经过 KDF 或直接用作 AEAD 密钥
- [ ] 所有错误码都被检查（不是只检查 `AEAD_OK`）

---

## 另见

- [`aead_common.h`](../api/aead_common.zh.md) — 状态码与不变式
- [streaming.zh.md](streaming.zh.md) — 两遍法与分片规则
- [backends.zh.md](backends.zh.md) — 常数时间后端选择
- [post-quantum.zh.md](post-quantum.zh.md) — 隐式拒绝与无组合器
- `docs/snippets/snippet_security.c` — 可编译示例
