# `aead_keywrap.h` — AES 密钥包装与带填充密钥包装

[English](aead_keywrap.en.md) | 简体中文

---

## 函数与常量

AES Key Wrap（RFC 3394）与 AES Key Wrap with Padding（RFC 5649）。密钥加密密钥
（KEK）可为 16、24 或 32 字节；内部使用 AES-ECB 完成包装。

---

## 长度辅助函数

```c
size_t aead_aes_kw_wrapped_len (size_t in_len);
size_t aead_aes_kwp_wrapped_len(size_t in_len);
```

| 函数 | 返回 |
| --- | --- |
| `aead_aes_kw_wrapped_len` | `in_len` 为 8 的倍数且不小于 16 时返回 `in_len + 8`；否则 0（不可包装） |
| `aead_aes_kwp_wrapped_len` | `in_len` 向上取整到 8 的倍数再加 8；`in_len == 0` 或超过 `0xFFFFFFFF` 时返回 0 |

---

## `aead_aes_kw_wrap` / `aead_aes_kw_unwrap`（RFC 3394）

```c
aead_status aead_aes_kw_wrap  (const uint8_t *kek, size_t kek_len,
                               const uint8_t *in, size_t in_len,
                               uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_aes_kw_unwrap(const uint8_t *kek, size_t kek_len,
                               const uint8_t *in, size_t in_len,
                               uint8_t *out, size_t out_cap, size_t *out_len);
```

| 项 | 说明 |
| --- | --- |
| 参数 | `kek_len` 必须为 16/24/32；`in_len` 必须为 8 的倍数且不小于 16 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_KEY_LEN`、`AEAD_ERR_INVALID_ARG`、`AEAD_ERR_BUFFER_TOO_SMALL`、`AEAD_ERR_OVERLAP`、`AEAD_ERR_AUTH_FAILED`（仅 unwrap），以及 `aead_key_init` 的后端错误 |
| 完整性 | unwrap 以常数时间校验 8 字节 IV（`A6A6A6A6A6A6A6A6`） |

已对 RFC 3394 §4.1 验证；unwrap 会拒绝包装数据中任意位置的单个比特翻转。

---

## `aead_aes_kwp_wrap` / `aead_aes_kwp_unwrap`（RFC 5649）

```c
aead_status aead_aes_kwp_wrap  (const uint8_t *kek, size_t kek_len,
                                const uint8_t *in, size_t in_len,
                                uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_aes_kwp_unwrap(const uint8_t *kek, size_t kek_len,
                                const uint8_t *in, size_t in_len,
                                uint8_t *out, size_t out_cap, size_t *out_len);
```

| 项 | 说明 |
| --- | --- |
| 参数 | 任意 `in_len` 在 1..`0xFFFFFFFF`；无 8 倍数要求 |
| 返回 | `AEAD_OK` |
| 错误 | 同上，外加超长输入的 `AEAD_ERR_LENGTH_LIMIT` |
| 完整性 | unwrap 校验 AIV 与长度字段；不匹配为 `AEAD_ERR_AUTH_FAILED` |

对 8 的倍数且不小于 16 字节的输入，KWP 在替代初始值下的密文与 KW 完全相同；测试
钉死了两个入口在该重叠区间的一致。
