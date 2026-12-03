# `aead_ecc.h` — X25519、X448、NIST P-256/P-384、ECDH 与 ECDSA

[English](aead_ecc.en.md) | 简体中文

---

## 函数与常量

四条曲线、三种操作：密钥生成、ECDH、ECDSA。X25519/X448 是 Montgomery 曲线，只支持
Diffie-Hellman；P-256/P-384 是 Weierstrass 曲线，同时支持 ECDH 与 ECDSA。

| 曲线 | 私钥 | 公钥 | 共享密钥 | ECDSA 签名 |
| --- | --- | --- | --- | --- |
| `AEAD_ECC_X25519` | 32 | 32 | 32 | 不适用 |
| `AEAD_ECC_X448` | 56 | 56 | 56 | 不适用 |
| `AEAD_ECC_P256` | 32 | 65（未压缩） | 32 | 64 |
| `AEAD_ECC_P384` | 48 | 97（未压缩） | 48 | 96 |

尺寸辅助函数对 `AEAD_ECC_NONE` 或越界值返回 0：

```c
size_t aead_ecc_priv_bytes  (aead_ecc_curve c);
size_t aead_ecc_pub_bytes   (aead_ecc_curve c);
size_t aead_ecc_shared_bytes(aead_ecc_curve c);
size_t aead_ecc_sig_bytes   (aead_ecc_curve c);
const char *aead_ecc_curve_name(aead_ecc_curve c);   /* 静态，永不 NULL */
int    aead_ecc_supported   (aead_ecc_curve c);      /* 范围内 1，否则 0 */
```

---

## 密钥生成

```c
aead_status aead_ecc_keygen(aead_ecc_curve c, uint8_t *priv, uint8_t *pub);
aead_status aead_ecc_keygen_derand(aead_ecc_curve c,
                                   const uint8_t *seed, size_t seed_len,
                                   uint8_t *priv, uint8_t *pub);
aead_status aead_ecc_pub_from_priv(aead_ecc_curve c,
                                   const uint8_t *priv, uint8_t *pub);
```

| 项 | 说明 |
| --- | --- |
| `aead_ecc_keygen` | 随机密钥对；`pub` 接收 `aead_ecc_pub_bytes(c)` 字节 |
| X25519/X448 私钥 | **未 clamp 的原始标量**；clamp 在标量乘内部完成，完全按 RFC 7748 |
| NIST 私钥 | `[1, n-1]` 内均匀标量 |
| `aead_ecc_keygen_derand` | 确定性，用于测试向量；`seed_len` 至少 `aead_ecc_priv_bytes(c)`；NIST 种子对群阶取模 |
| 错误 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_NOT_SUPPORTED`（无熵源）、`AEAD_ERR_INVALID_ARG` |

---

## ECDH

```c
aead_status aead_ecc_ecdh(aead_ecc_curve c, const uint8_t *priv,
                          const uint8_t *peer_pub, uint8_t *shared);
```

| 项 | 说明 |
| --- | --- |
| 结果 | `shared = priv * peer_pub`，`aead_ecc_shared_bytes(c)` 字节 |
| NIST 对端公钥 | 未压缩（65/97）或压缩（33/49）SEC1；首字节 tag 决定长度 |
| 错误 | 小阶 X25519/X448 对端（全零共享密钥）或非法/无穷远 NIST 对端点时为 `AEAD_ERR_AUTH_FAILED` |
| `AUTH_FAILED` 时 | `shared` 被清零 |
| 常数时间 | 是——Montgomery ladder / 固定窗口标量乘 |

**密钥协商必须用 `aead_ecc_ecdh`，不能用裸 `aead_ecc_x25519`/`x448`**：只有前者
进行小阶点检查。

---

## 裸 RFC 7748 标量乘

```c
aead_status aead_ecc_x25519(uint8_t out[32], const uint8_t scalar[32], const uint8_t point[32]);
aead_status aead_ecc_x448  (uint8_t out[56], const uint8_t scalar[56], const uint8_t point[56]);
```

**即使全零也**返回 u 坐标，以便精确复现 RFC 7748 测试向量。此处不做小阶拒绝。

---

## ECDSA（仅 NIST 曲线）

```c
aead_status aead_ecc_ecdsa_sign  (aead_ecc_curve c, const uint8_t *priv, aead_hash_alg hash,
                                  const uint8_t *msg, size_t msg_len,
                                  uint8_t *sig, size_t sig_cap, size_t *sig_len);
aead_status aead_ecc_ecdsa_sign_digest(aead_ecc_curve c, const uint8_t *priv, aead_hash_alg hash,
                                  const uint8_t *digest, size_t digest_len,
                                  uint8_t *sig, size_t sig_cap, size_t *sig_len);
aead_status aead_ecc_ecdsa_verify(aead_ecc_curve c, const uint8_t *pub, aead_hash_alg hash,
                                  const uint8_t *msg, size_t msg_len,
                                  const uint8_t *sig, size_t sig_len);
aead_status aead_ecc_ecdsa_verify_digest(aead_ecc_curve c, const uint8_t *pub, aead_hash_alg hash,
                                  const uint8_t *digest, size_t digest_len,
                                  const uint8_t *sig, size_t sig_len);
```

| 项 | 说明 |
| --- | --- |
| 签名格式 | 裸 `r ‖ s`，各自零填充到群阶宽度（`aead_ecc_sig_bytes`） |
| 接受的哈希 | SHA-1、SHA-224、SHA-256、SHA-384、SHA-512；`AEAD_HASH_NONE` 为 `AEAD_ERR_INVALID_ARG` |
| 验证失败 | 恒为 `AEAD_ERR_AUTH_FAILED`，绝不用结构性错误码，故不可作为 oracle |
| nonce | 按 RFC 6979 确定性生成 |
| 错误 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_NOT_SUPPORTED`（Montgomery 曲线）、`AEAD_ERR_INTERNAL` |

接受 SHA-1 是为了复现 RFC 6979 与 CAVP 向量。**TLS 1.2/1.3 禁止 SHA-1 签名**；
该策略属于 TLS 层，TLS 层必须只请求 SHA-256 或更强。

---

## DER 签名（TLS 线上格式）

```c
aead_status aead_ecc_ecdsa_sign_der  (aead_ecc_curve c, const uint8_t *priv, aead_hash_alg hash,
                                      const uint8_t *msg, size_t msg_len,
                                      uint8_t *der, size_t der_cap, size_t *der_len);
aead_status aead_ecc_ecdsa_verify_der(aead_ecc_curve c, const uint8_t *pub, aead_hash_alg hash,
                                      const uint8_t *msg, size_t msg_len,
                                      const uint8_t *der, size_t der_len);
```

TLS 以 `ECDSA-Sig-Value ::= SEQUENCE { INTEGER r, INTEGER s }` 携带 ECDSA 签名，
而非 `r ‖ s`。这两个函数直接产出与消费该编码。`der_cap` 至少
`8 + 2 * (sig_bytes / 2 + 3)`；P-256 需 72 字节，P-384 需 106 字节。

---

## 点编码

```c
aead_status aead_ecc_point_compress  (aead_ecc_curve c, const uint8_t *pub, uint8_t *compressed, size_t compressed_cap, size_t *compressed_len);
aead_status aead_ecc_point_decompress(aead_ecc_curve c, const uint8_t *compressed, size_t compressed_len, uint8_t *pub, size_t pub_cap);
aead_status aead_ecc_pub_check       (aead_ecc_curve c, const uint8_t *pub);
```

| 函数 | 行为 |
| --- | --- |
| `point_compress` | 未压缩 → SEC1 压缩（33/49 字节） |
| `point_decompress` | 压缩 → 未压缩，并校验曲线方程 |
| `pub_check` | 校验公钥在曲线上且非单位元 |

`pub_check` 是在 `ecdh` 之前对不可信对端公钥做的廉价预校验；`ecdh` 会再次校验，
所以 `pub_check` 是优化，不是替代。

---

## 验证依据

X25519/X448 对 RFC 7748 §5.2/§6.1/§6.2；P-256/P-384 对 NIST CAVP；SEC1 压缩
往返；压缩对端公钥的 ECDH；小阶与离曲线点拒绝；ECDSA 篡改拒绝；两条 NIST 曲线的
RFC 6979 确定性 nonce。
