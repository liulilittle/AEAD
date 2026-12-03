# `aead_pubkey.h` — RSA 与 DSA

[English](aead_pubkey.en.md) | 简体中文

---

## 函数与常量

RSA（RFC 8017）与 DSA（FIPS 186-5），含 DER/PEM 序列化。所有函数使用无指针的
定长结构体（`aead_rsa_priv`、`aead_rsa_pub`、`aead_dsa_*`），可复制并在新地址
使用。

| 哈希 id | 字节 |
| --- | --- |
| `AEAD_HASH_SHA1` | 20 |
| `AEAD_HASH_SHA224` | 28 |
| `AEAD_HASH_SHA256` | 32 |
| `AEAD_HASH_SHA384` | 48 |
| `AEAD_HASH_SHA512` | 64 |

```c
size_t aead_hash_bytes(aead_hash_alg alg);   /* NONE 或越界返回 0 */
```

### 随机源钩子

```c
typedef aead_status (*aead_pubkey_rng_fn)(uint8_t *out, size_t len);
void aead_pubkey_set_rng(aead_pubkey_rng_fn fn);
```

**仅**影响密钥生成、OAEP 加密、PSS 签名、DSA 参数/密钥生成与素数生成；绝不影响
验证或解密。传 `NULL` 恢复操作系统 CSPRNG。该钩子是**进程全局、非线程局部**——
在启动时任何线程使用本库之前设置一次。

---

## RSA 密钥生成与检查

```c
aead_status aead_rsa_keygen(unsigned bits, unsigned rounds, aead_rsa_priv *priv);
aead_status aead_rsa_pub_from_priv(aead_rsa_pub *pub, const aead_rsa_priv *priv);
aead_status aead_rsa_priv_check(const aead_rsa_priv *priv);
```

| 项 | 说明 |
| --- | --- |
| `bits` | 模数位数（2048/3072/4096 为实用值） |
| `rounds` | 素数生成的 Miller-Rabin 轮数 |
| `priv_check` | 校验 `n == p*q`、`e*d == 1 mod lcm(p-1,q-1)` 与 CRT 值 |
| 错误 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`、`AEAD_ERR_NOT_SUPPORTED`（无熵） |

---

## 裸 RSA 原语（RFC 8017 §5）

```c
aead_status aead_rsa_rsaep (const aead_rsa_pub  *pub,  const uint8_t *in, size_t in_len,
                            uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_rsa_rsadp (const aead_rsa_priv *priv, const uint8_t *in, size_t in_len,
                            uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_rsa_rsasp1(const aead_rsa_priv *priv, const uint8_t *in, size_t in_len,
                            uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_rsa_rsavp1(const aead_rsa_pub  *pub,  const uint8_t *in, size_t in_len,
                            uint8_t *out, size_t out_cap, size_t *out_len);
```

`in` 必须恰为模数长度，结果同长度。存在只为 KAT 与自定义填充的协议服务。它们本身
**不是**加密或签名方案。

---

## RSAES-PKCS1-v1_5（RFC 8017 §7.2）

```c
aead_status aead_rsa_v15_encrypt      (const aead_rsa_pub  *pub, const uint8_t *msg, size_t msg_len,
                                       uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_rsa_v15_decrypt      (const aead_rsa_priv *priv, const uint8_t *ct, size_t ct_len,
                                       uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_rsa_v15_encrypt_seed (const aead_rsa_pub  *pub, const uint8_t *msg, size_t msg_len,
                                       const uint8_t *seed, size_t seed_len,
                                       uint8_t *out, size_t out_cap, size_t *out_len);
```

| 项 | 说明 |
| --- | --- |
| 填充 | 随机非零字节，密文每次不同 |
| 解密失败 | **所有**失败（长度错、首字节错、缺分隔符、整数越界）在相同工作量后返回 `AEAD_ERR_AUTH_FAILED`，并清零 `out` |
| `encrypt_seed` | PKCS #1 向量的确定性变体；`seed` 长度等于填充字节数 |

**新协议禁止使用 PKCS#1 v1.5 加密。** 它天生易受 Bleichenbacher 类 oracle 攻击；
此处的常数时间失败路径只能降低、不能消除风险，且 RFC 10015 已废弃使用它的 TLS 1.2
静态 RSA 路径。

---

## RSAES-OAEP（RFC 8017 §7.1）

```c
aead_status aead_rsa_oaep_encrypt     (const aead_rsa_pub  *pub, aead_hash_alg hash,
                                       const uint8_t *label, size_t label_len,
                                       const uint8_t *msg, size_t msg_len,
                                       uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_rsa_oaep_decrypt     (const aead_rsa_priv *priv, aead_hash_alg hash,
                                       const uint8_t *label, size_t label_len,
                                       const uint8_t *ct, size_t ct_len,
                                       uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_rsa_oaep_encrypt_seed(const aead_rsa_pub  *pub, aead_hash_alg hash,
                                       const uint8_t *label, size_t label_len,
                                       const uint8_t *msg, size_t msg_len,
                                       const uint8_t *seed,
                                       uint8_t *out, size_t out_cap, size_t *out_len);
```

| 项 | 说明 |
| --- | --- |
| `hash` | 同时选择标签哈希与 MGF1；仅接受 SHA-1 与 SHA-256 |
| `label` | `label_len == 0` 时可为 `NULL` |
| 解密失败 | `AEAD_ERR_AUTH_FAILED`，`out` 被清零 |
| `encrypt_seed` | `seed` 必须恰为哈希长度 |

---

## RSASSA-PKCS1-v1_5（RFC 8017 §8.2）

```c
aead_status aead_rsa_v15_sign         (const aead_rsa_priv *priv, aead_hash_alg hash,
                                       const uint8_t *msg, size_t msg_len,
                                       uint8_t *sig, size_t sig_cap, size_t *sig_len);
aead_status aead_rsa_v15_verify       (const aead_rsa_pub  *pub,  aead_hash_alg hash,
                                       const uint8_t *msg, size_t msg_len,
                                       const uint8_t *sig, size_t sig_len);
aead_status aead_rsa_v15_sign_digest  (const aead_rsa_priv *priv, aead_hash_alg hash,
                                       const uint8_t *digest, size_t digest_len,
                                       uint8_t *sig, size_t sig_cap, size_t *sig_len);
aead_status aead_rsa_v15_verify_digest(const aead_rsa_pub  *pub,  aead_hash_alg hash,
                                       const uint8_t *digest, size_t digest_len,
                                       const uint8_t *sig, size_t sig_len);
```

签名长度恰为模数长度。验证只返回 `AEAD_OK` 或 `AEAD_ERR_AUTH_FAILED`。

---

## RSASSA-PSS（RFC 8017 §8.1）

```c
#define AEAD_RSA_PSS_AUTO_SALT 0xffffffffu

aead_status aead_rsa_pss_sign     (const aead_rsa_priv *priv, aead_hash_alg hash,
                                   uint32_t salt_len, const uint8_t *msg, size_t msg_len,
                                   uint8_t *sig, size_t sig_cap, size_t *sig_len);
aead_status aead_rsa_pss_verify   (const aead_rsa_pub  *pub,  aead_hash_alg hash,
                                   uint32_t salt_len, const uint8_t *msg, size_t msg_len,
                                   const uint8_t *sig, size_t sig_len);
aead_status aead_rsa_pss_sign_salt(const aead_rsa_priv *priv, aead_hash_alg hash,
                                   const uint8_t *msg, size_t msg_len,
                                   const uint8_t *salt, size_t salt_len,
                                   uint8_t *sig, size_t sig_cap, size_t *sig_len);
```

| 参数 | 行为 |
| --- | --- |
| `salt_len == AEAD_RSA_PSS_AUTO_SALT` | 签名用哈希长度（标准 profile）；验证接受任意可容纳的盐长度，与 OpenSSL 默认一致 |
| 其他 `salt_len` | 要求恰为该盐长度 |

`sign_salt` 是 RFC 8017 附录 A.2.3 向量的确定性形式。

---

## RSA DER 与 PEM

```c
typedef enum aead_rsa_format {
    AEAD_RSA_FORMAT_PKCS1_PRIVATE = 1,  /* RSAPrivateKey        */
    AEAD_RSA_FORMAT_PKCS8         = 2,  /* PrivateKeyInfo       */
    AEAD_RSA_FORMAT_PKCS1_PUBLIC  = 3,  /* RSAPublicKey         */
    AEAD_RSA_FORMAT_SPKI          = 4   /* SubjectPublicKeyInfo */
} aead_rsa_format;
```

八个函数为 `{私,公}` × `{导出,导入}` × `{der,pem}` 的组合：

```c
aead_status aead_rsa_priv_to_der  (const aead_rsa_priv *priv, aead_rsa_format format, uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_rsa_priv_from_der(aead_rsa_priv *priv, aead_rsa_format format, const uint8_t *der, size_t der_len);
aead_status aead_rsa_pub_to_der   (const aead_rsa_pub  *pub,  aead_rsa_format format, uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_rsa_pub_from_der (aead_rsa_pub  *pub,  aead_rsa_format format, const uint8_t *der, size_t der_len);
aead_status aead_rsa_priv_to_pem  (const aead_rsa_priv *priv, aead_rsa_format format, char *out, size_t out_cap, size_t *out_len);
aead_status aead_rsa_priv_from_pem(aead_rsa_priv *priv, aead_rsa_format format, const char *pem);
aead_status aead_rsa_pub_to_pem   (const aead_rsa_pub  *pub,  aead_rsa_format format, char *out, size_t out_cap, size_t *out_len);
aead_status aead_rsa_pub_from_pem (aead_rsa_pub  *pub,  aead_rsa_format format, const char *pem);
```

| 项 | 说明 |
| --- | --- |
| PEM 输出 | base64、**64 列**、CRLF 行尾、匹配的 armour |
| PEM 输入 | 接受 LF/CRLF/CR，忽略正文空白，接受与所请求格式匹配的任一 PEM 标签 |
| `out` | 成功时以 NUL 结尾 |
| 上界 | 4096 位 PKCS #8 密钥最多需 2400 字节；调用方用 3000 是安全上界 |

---

## DSA（FIPS 186-5）

支持的 `(l_bits, n_bits)`：**(2048,224)、(2048,256)、(3072,256)**。

```c
aead_status aead_dsa_params_generate(unsigned l_bits, unsigned n_bits, aead_dsa_params *params);
aead_status aead_dsa_params_check   (const aead_dsa_params *params);
aead_status aead_dsa_keygen         (const aead_dsa_params *params, aead_dsa_priv *priv);
aead_status aead_dsa_pub_from_priv  (aead_dsa_pub *pub, const aead_dsa_priv *priv);
```

| 项 | 说明 |
| --- | --- |
| `params_generate` | FIPS 186-5 A.2.1/A.2.3 可能素数构造，SHA-256 种子派生。**慢**：3072/256 需数十秒到数分钟。生成一次并缓存；生产系统用已公布群 |
| `params_check` | p、q 素性，g 的子群阶，尺寸 |

签名与验证：

```c
aead_status aead_dsa_sign         (const aead_dsa_priv *priv, aead_hash_alg hash,
                                   const uint8_t *msg, size_t msg_len,
                                   uint8_t *sig, size_t sig_cap, size_t *sig_len);
aead_status aead_dsa_verify       (const aead_dsa_pub  *pub,  aead_hash_alg hash,
                                   const uint8_t *msg, size_t msg_len,
                                   const uint8_t *sig, size_t sig_len);
aead_status aead_dsa_sign_digest  (const aead_dsa_priv *priv, aead_hash_alg hash,
                                   const uint8_t *digest, size_t digest_len,
                                   uint8_t *sig, size_t sig_cap, size_t *sig_len);
aead_status aead_dsa_verify_digest(const aead_dsa_pub  *pub,  aead_hash_alg hash,
                                   const uint8_t *digest, size_t digest_len,
                                   const uint8_t *sig, size_t sig_len);
aead_status aead_dsa_k_rfc6979    (const aead_dsa_priv *priv, aead_hash_alg hash,
                                   const uint8_t *digest, size_t digest_len,
                                   uint8_t *k, size_t k_cap, size_t *k_len);
```

| 项 | 说明 |
| --- | --- |
| nonce | RFC 6979 确定性 |
| 哈希 | SHA-256/384/512；遗留参数集接受 SHA-1/SHA-224 |
| 摘要截断 | 最左 `min(N, outlen)` 位，符合 FIPS 186-5 |
| 签名 | 长度 `2 * q_bytes` |
| 验证失败 | `AEAD_ERR_AUTH_FAILED` |
| `k_rfc6979` | 暴露确定性 `k`，供 KAT 与外部测试框架 |

## DSA DER 与 PEM

```c
typedef enum aead_dsa_format {
    AEAD_DSA_FORMAT_PKCS8  = 1,   /* 含 DSA 参数的 PrivateKeyInfo   */
    AEAD_DSA_FORMAT_SPKI   = 2    /* SubjectPublicKeyInfo           */
} aead_dsa_format;
```

八个函数，`{私,公}` × `{导出,导入}` × `{der,pem}`：

```c
aead_status aead_dsa_priv_to_der  (const aead_dsa_priv *priv, aead_dsa_format format, uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_dsa_priv_from_der(aead_dsa_priv *priv, aead_dsa_format format, const uint8_t *der, size_t der_len);
aead_status aead_dsa_pub_to_der   (const aead_dsa_pub  *pub,  aead_dsa_format format, uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_dsa_pub_from_der (aead_dsa_pub  *pub,  aead_dsa_format format, const uint8_t *der, size_t der_len);
aead_status aead_dsa_priv_to_pem  (const aead_dsa_priv *priv, aead_dsa_format format, char *out, size_t out_cap, size_t *out_len);
aead_status aead_dsa_priv_from_pem(aead_dsa_priv *priv, aead_dsa_format format, const char *pem);
aead_status aead_dsa_pub_to_pem   (const aead_dsa_pub  *pub,  aead_dsa_format format, char *out, size_t out_cap, size_t *out_len);
aead_status aead_dsa_pub_from_pem (aead_dsa_pub  *pub,  aead_dsa_format format, const char *pem);
```

| 项 | 说明 |
| --- | --- |
| DER 格式 | 私钥 `AEAD_DSA_FORMAT_PKCS8`，公钥 `AEAD_DSA_FORMAT_SPKI` |
| PEM 输出 | base64，**64 列**，CRLF 结尾，匹配 armour |
| PEM 输入 | 接受 LF/CRLF/CR，忽略正文空白，接受与所请求格式匹配的任意 PEM 标签 |
| `out`（DER/PEM） | 成功时 NUL 结尾 |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`（格式错）、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_INTERNAL`（DER 格式错误） |

DSA 参数（p、q、g）随 PKCS #8 / SPKI 结构一起传输；因此 `from_der`/`from_pem`
恢复的是**完全可用的密钥**，而不仅是私钥标量。

---

## 验证依据

RSA 加密与签名与 OpenSSL 双向互操作；PKCS #1 v1.5 与 OAEP 遵循 RFC 8017；PSS 对照
RFC 自带测试向量；DSA 对照 FIPS 186-5 与 OpenSSL。
