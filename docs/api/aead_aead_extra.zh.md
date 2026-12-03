# `aead_aead_extra.h` — AEGIS、XAES-256-GCM 与 Ascon-AEAD128

[English](aead_aead_extra.en.md) | 简体中文

---

## 函数与常量

这些 AEAD 不适配 `aead_key`/`aead_mode` 流程，因此每次调用直接给原始密钥。全部为
一次性接口，没有流式接口。

| 算法 id | 密钥 | nonce | tag |
| --- | --- | --- | --- |
| `AEAD_EXTRA_AEGIS128L` | 16 | 16 | 16 或 32 |
| `AEAD_EXTRA_AEGIS256` | 32 | 32 | 16 或 32 |
| `AEAD_EXTRA_AEGIS128X2` / `_X4` | 16 | 16 | 16 或 32 |
| `AEAD_EXTRA_AEGIS256X2` / `_X4` | 32 | 32 | 16 或 32 |
| `AEAD_EXTRA_XAES_256_GCM` | 32 | 24 | 16 |
| `AEAD_EXTRA_ASCON_AEAD128` | 16 | 16 | 16 |

`AEAD_EXTRA_COUNT` 是哨兵，永不是有效算法。

---

## 元数据

```c
size_t      aead_extra_key_bytes  (aead_extra_alg a);
size_t      aead_extra_nonce_bytes(aead_extra_alg a);
size_t      aead_extra_tag_bytes  (aead_extra_alg a);
const char *aead_extra_name       (aead_extra_alg a);
```

| 项 | 说明 |
| --- | --- |
| 返回 | 所需字节数；未知 id 返回 0；`name` 返回静态存储，已知 id 永不为 `NULL` |
| 线程安全 | 是（无状态） |

---

## `aead_extra_seal`

```c
aead_status aead_extra_seal(aead_extra_alg a,
                            const uint8_t *key, size_t key_len,
                            const uint8_t *nonce, size_t nonce_len,
                            const uint8_t *aad, size_t aad_len,
                            const uint8_t *in, size_t in_len,
                            uint8_t *out, size_t out_cap,
                            uint8_t *tag, size_t tag_len);
```

| 项 | 说明 |
| --- | --- |
| `key_len` / `nonce_len` | 必须等于元数据值 |
| `aad` | `aad_len == 0` 时可为 `NULL` |
| `in` | `in_len == 0` 时可为 `NULL` |
| `out` | 必须有 `in_len` 字节空间；`NULL` 被拒绝 |
| `tag_len` | AEGIS 变体为 16 或 32，其余必须恰为元数据 tag 长度 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_KEY_LEN`、`AEAD_ERR_INVALID_ARG`、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_OVERLAP`，以及后端错误 |
| 原地 | 支持 `out == in` |

---

## `aead_extra_open`

```c
aead_status aead_extra_open(aead_extra_alg a,
                            const uint8_t *key, size_t key_len,
                            const uint8_t *nonce, size_t nonce_len,
                            const uint8_t *aad, size_t aad_len,
                            const uint8_t *in, size_t in_len,
                            uint8_t *out, size_t out_cap,
                            const uint8_t *tag, size_t tag_len);
```

| 项 | 说明 |
| --- | --- |
| 仅验证 | `in_len > 0` 时传 `out == NULL`：只校验 tag，不写任何输出 |
| 返回 | `AEAD_OK` 或 `AEAD_ERR_AUTH_FAILED` |
| 失败时 | 清零整个 `out[0 .. out_cap)` 范围，而非仅 `in_len` 字节 |
| 其他错误 | 长度规则同 `aead_extra_seal` |

对以上任一算法，同一密钥下 nonce 绝不可重复；本库无状态，无法检测重用。
