# `aead_tls.h` — TLS 密码套件注册表与记录层保护

[English](aead_tls.en.md) | 简体中文

---

## 函数与常量

两个独立部分：

1. **全部 356 个 IANA 注册 TLS 密码套件的生成式注册表**，含每套件的规范性状态与
   可机器检查的 profile 谓词。
2. **记录层保护**，覆盖 TLS 1.3、TLS 1.2 AEAD、TLS 1.2/1.1/1.0 CBC+HMAC 与
   SSL 3.0。

注册表由 IANA 的 `tls-parameters-4.csv` 生成（源 SHA-256 与生成器记录在
`aead_tls_suites.inc`）。记录层的期望值用从 RFC 原文独立编写的 oracle 校验，而非
比对某个现有 TLS 实现。

标准基线：**RFC 9846（2026-07）废止 RFC 8446 与 RFC 5246**；**RFC 10015
（2026-07）**废弃 TLS 1.2 静态 RSA 与非临时 FFDH；**RFC 8996** 退役 TLS
1.0/1.1；**RFC 7465** 禁止 RC4。

---

## 版本与内容类型常量

| 宏 | 值 |
| --- | --- |
| `AEAD_TLS_VERSION_SSL3_0` | 0x0300 |
| `AEAD_TLS_VERSION_TLS1_0` | 0x0301 |
| `AEAD_TLS_VERSION_TLS1_1` | 0x0302 |
| `AEAD_TLS_VERSION_TLS1_2` | 0x0303 |
| `AEAD_TLS_VERSION_TLS1_3` | 0x0304 |
| `AEAD_TLS_CT_CHANGE_CIPHER_SPEC` | 20 |
| `AEAD_TLS_CT_ALERT` | 21 |
| `AEAD_TLS_CT_HANDSHAKE` | 22 |
| `AEAD_TLS_CT_APPLICATION_DATA` | 23 |
| `AEAD_TLS_MAX_FRAGMENT` | 16384 |
| `AEAD_TLS_MAX_RECORD_BODY` | 16384 + 128 |

**线上 TLS 1.3 记录的 `legacy_record_version` 是 0x0303，不是 0x0304**
（RFC 9846 §5.1）。`AEAD_TLS_VERSION_TLS1_3`（0x0304）是传给
`aead_tls_record_init` 的*协议*版本；出现在 AAD 与五字节头里的是 0x0303。若把头
写成 0x0304，AAD 认证的是一个真实对端从不发送的头：密文仍匹配，只有 tag 不同。

---

## 注册表访问器

```c
size_t aead_tls_suite_count(void);
const aead_tls_suite_info *aead_tls_suite_at(size_t index);
const aead_tls_suite_info *aead_tls_suite_find(uint16_t id);
int     aead_tls_suite_is_aead (const aead_tls_suite_info *s);
int     aead_tls_suite_is_tls13(const aead_tls_suite_info *s);
int     aead_tls_suite_is_scsv (const aead_tls_suite_info *s);
uint8_t aead_tls_suite_tag_len   (const aead_tls_suite_info *s);
uint8_t aead_tls_suite_nonce_len (const aead_tls_suite_info *s);
```

| 函数 | 行为 |
| --- | --- |
| `aead_tls_suite_count` | 具体套件数，永不为 0 |
| `aead_tls_suite_at` | 按索引 `[0, count)` 取行，越界返回 `NULL` |
| `aead_tls_suite_find` | 按两字节线上 id 取行，IANA 未分配时返回 `NULL` |
| `..._is_aead/_is_tls13/_is_scsv` | 谓词；`NULL` 返回 0 |
| `..._tag_len/_nonce_len` | AEAD tag 长度 / nonce 长度（字节） |

### `aead_tls_suite_info`

| 字段 | 含义 |
| --- | --- |
| `id` | 两字节线上值 |
| `name` | IANA 注册名（永不为 `NULL`） |
| `kex`, `cipher`, `mac` | 解析出的密钥交换 / 批量密码 / MAC 族 |
| `key_len` | 批量密钥字节（0 = 不加密） |
| `tag_len` | AEAD tag 或 HMAC 输出长度 |
| `block_len` | 流/AEAD 为 1 |
| `fixed_iv_len` | TLS 1.3：完整 IV；TLS 1.2 AEAD：4 字节 salt；CBC：IV |
| `explicit_len` | TLS 1.2 AEAD：记录中携带的字节数 |
| `is_aead`, `is_stream`, `is_tls13` | 分类标志 |
| `recommended`, `dtls_ok` | IANA "Recommended" / "DTLS-OK" |

所有行视为只读；指向静态存储。

### TLS 1.3 成员判定用显式 id 集合

`is_tls13` 由显式集合 `{0x1301-0x1307, 0x00C6, 0x00C7, 0x006E-0x0071}` 判定，
**不**按名字形状。按名字形状会误收 RFC 9150 的 `TLS_SHA256_SHA256` 与 SCSV 值。

---

## `aead_tls_suite_status`

```c
aead_tls_status aead_tls_suite_status(const aead_tls_suite_info *s,
                                      const char **reason);
```

返回 `AEAD_TLS_STATUS_OK`、`_DEPRECATED`、`_DISCOURAGED`、`_NOT_A_CIPHER` 或
`_UNASSIGNED`，可选写出引用 RFC 的原因串。`reason` 可为 `NULL`。

逐条规则均可追溯到文档：

| 规则 | 状态 |
| --- | --- |
| RFC 7465：任何 RC4 套件 | DEPRECATED（MUST NOT） |
| RFC 8996：仅 TLS 1.0/1.1 的套件 | DEPRECATED |
| RFC 10015：TLS 1.2 静态 RSA kex | DEPRECATED（MUST NOT offer） |
| RFC 10015：TLS 1.2 非临时 FFDH | DEPRECATED（MUST NOT offer） |
| RFC 10015：TLS 1.2 静态 ECDH | DISCOURAGED |
| RFC 10015：TLS 1.2 临时 FFDH | DISCOURAGED |
| RFC 9150：`TLS_SHA256_SHA256` / `_SHA384_SHA384` | DEPRECATED（仅完整性） |
| NULL 加密套件 | DEPRECATED |
| 3DES / DES / RC2 / IDEA / 出口级 | DEPRECATED |
| SCSV 信令值 | NOT_A_CIPHER |
| 其余 | OK（无法分类时故意沉默） |

---

## `aead_tls_suite_meets_tctp_profile`

```c
int aead_tls_suite_meets_tctp_profile(const aead_tls_suite_info *s);
```

当套件满足 `F:\tctp` 项目强制的 TLS 1.2 profile 时返回 1：**ECDHE 密钥交换 +
AEAD 密码**（GCM 或 ChaCha20-Poly1305），无 CBC、无 RC4、无 3DES、无静态 RSA、
无有限域 DH。该约束因此可被机器检查，而非停留在评审意见里。

对"P-256/X25519 + AES-GCM + ChaCha20-Poly1305"的构建，合格的 TLS 1.2 套件是
`0xC02F`、`0xC030`、`0xC02B`、`0xCCA8`，TLS 1.3 为 `0x1301`。

---

## 记录层密钥材料

```c
typedef struct aead_tls_record_keys {
    const uint8_t *key;      size_t key_len;
    const uint8_t *iv;       size_t iv_len;
    const uint8_t *mac_key;  size_t mac_key_len;
} aead_tls_record_keys;
```

| 字段 | TLS 1.3 | TLS 1.2 AEAD | TLS 1.2 / 1.1 / 1.0 / SSL 3.0 CBC |
| --- | --- | --- | --- |
| `key` | 通信密钥 | 通信密钥 | 批量密钥 |
| `iv` | 每方向 IV（`fixed_iv_len`） | 4 字节 salt | 初始 IV（`block_len`） |
| `mac_key` | 未使用 | 未使用 | HMAC 密钥（`mac_key_len`） |

---

## 记录上下文

```c
#define AEAD_TLS_RECORD_CTX_BYTES 640u
#define AEAD_TLS_RECORD_CTX_ALIGN 64u

typedef struct aead_tls_record_ctx {
    AEAD_ALIGN(AEAD_TLS_RECORD_CTX_ALIGN) uint8_t opaque[AEAD_TLS_RECORD_CTX_BYTES];
} aead_tls_record_ctx;
```

640 字节 = 384 字节扩展 AEAD 密钥表（首成员，64 字节对齐）加原始密钥/IV/MAC 材料
与标量。编译期断言保证内部状态不超过该尺寸。

---

## `aead_tls_record_init`

```c
aead_status aead_tls_record_init(aead_tls_record_ctx *ctx,
                                 uint16_t version,
                                 const aead_tls_suite_info *suite,
                                 const aead_tls_record_keys *keys,
                                 uint64_t initial_seq);
```

| 项 | 说明 |
| --- | --- |
| 参数 | `version` — 选记录格式的 `AEAD_TLS_VERSION_*`；`suite` — 注册表行；`keys` — 见上表 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INVALID_ARG`（版本越界，或此构建无法驱动的批量密码）、`AEAD_ERR_KEY_LEN`、`AEAD_ERR_NOT_SUPPORTED` |
| 常数时间 | 仅密钥设置；无随密钥变化的时序 |

**记录层支持的批量密码**：AES-128/256（GCM、CCM、CBC）、ChaCha20-Poly1305、
SM4（GCM、CCM）。记录层无法驱动的套件（DES、3DES、Camellia、ARIA、SEED、RC2、
IDEA）仍存在于注册表，但 `record_init` 返回 `AEAD_ERR_NOT_SUPPORTED`；它们各自头
文件中的原语函数照常可用。

---

## `aead_tls_record_seal`

```c
aead_status aead_tls_record_seal(const aead_tls_record_ctx *ctx,
                                 uint64_t seq,
                                 uint8_t content_type,
                                 const uint8_t *aad_header, size_t aad_header_len,
                                 const uint8_t *plaintext, size_t plaintext_len,
                                 uint8_t *out, size_t out_cap,
                                 size_t *out_len);
```

| 项 | 说明 |
| --- | --- |
| `content_type` | `AEAD_TLS_CT_*` 值 |
| `aad_header` | 五字节 TLS 记录头；由调用方持有，因为保护完成前不知体长度 |
| `out` | 完整受保护记录 **body**（头部之后的一切） |
| `out_cap` | 至少 `aead_tls_record_seal_bound(suite, plaintext_len)` |
| `seq` | 记录序号；上下文不持有它 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_LENGTH_LIMIT`、`AEAD_ERR_STATE` |

AAD 在内部由 `seq`、`content_type`、头中的版本与**明文**长度构造。这点很重要：
调用方在加密前无法知道密文长度，且内容类型必须取自 `content_type` 参数，而非调用
方写入头缓冲的字节。

对 **TLS 1.3**，内层明文在此构造为 `content || type || zeros`（零填充）；头中的
外层记录类型恒为 `application_data`（23）。因此 body 只增加 1 加 tag，而非真实内容
类型的值。

对 **TLS 1.2 ChaCha20-Poly1305**，nonce 是 `keys->iv` 的 4 字节 salt 加记录中
携带的 8 字节显式 nonce，与 AES-GCM 同形。

---

## `aead_tls_record_open`

```c
aead_status aead_tls_record_open(const aead_tls_record_ctx *ctx,
                                 uint64_t seq,
                                 const uint8_t *aad_header, size_t aad_header_len,
                                 const uint8_t *body, size_t body_len,
                                 uint8_t *out, size_t out_cap,
                                 size_t *out_len, uint8_t *out_type);
```

| 项 | 说明 |
| --- | --- |
| `body`, `body_len` | 受保护记录 body（头部之后） |
| `out_type` | 恢复的内容类型；TLS 1.3 取自内层明文，否则取头部类型 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_LENGTH_LIMIT`、`AEAD_ERR_AUTH_FAILED`、`AEAD_ERR_STATE` |

**认证失败与填充失败不可区分。** 两者都返回 `AEAD_ERR_AUTH_FAILED`，所有失败路径
执行相同工作量，且故意不提供单独的"坏填充"状态，使调用方无法构造填充 oracle。

SSL 3.0 是必须理解的例外：它**没有显式每记录 IV**，且只定义最后一个填充字节
（RFC 6101 §5.2.3.2）。这是 POODLE 的结构性成因，也是 TLS 1.0/SSL 3.0 不得使用的
原因。记录层为互操作而忠实实现它，不构成推荐。

---

## `aead_tls_record_seal_bound`

```c
size_t aead_tls_record_seal_bound(const aead_tls_suite_info *suite,
                                  size_t plaintext_len);
```

最坏情况受保护 body 长度。**从不低估**，因此按此分配总能 seal。它可能高估：对
AES-128-CBC-SHA 与 16384 字节分片，它返回 16437，而 `seal` 实际写 16432。

调用 `open` 时必须用 `seal` 返回的 `out_len`，**不要**用该 bound。把 bound 传给
`open` 会把不属于该记录的字节交给解码器。

`suite` 为 `NULL` 或长度会溢出时返回 0。

---

## `aead_tls_record_clear`

```c
void aead_tls_record_clear(aead_tls_record_ctx *ctx);
```

清零上下文。幂等；对已清零上下文安全。

---

## 另见

- [`aead_tls_handshake.h`](aead_tls_handshake.zh.md) — L2 握手状态机
  （消息顺序、Transcript-Hash、Finished、密钥调度），传输无关
- [`aead_kdf.h`](aead_kdf.zh.md) — TLS PRF、密钥调度、Finished 与 exporter
