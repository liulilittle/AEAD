# `aead_rc4.h` — RC4 流密码（遗留，不安全）

[English](aead_rc4.en.md) | 简体中文

---

## 函数与常量

RC4，提供可复制的流式状态。**RC4 已被攻破**：密钥流存在统计偏差（最著名的是
Fluhrer-McGrew 偏差），RFC 7465 禁止在 TLS 中使用（`MUST NOT`）。仅用于解密
遗留数据和运行 RFC 6229 KAT。

| 宏 | 值 |
| --- | --- |
| `AEAD_RC4_MAX_KEY_BYTES` | 256 |
| `AEAD_RC4_STATE_BYTES` | 258 |

`aead_rc4_ctx` 是无指针的普通结构体，可复制并在新地址使用。

---

## `aead_rc4_init` / `aead_rc4_init_drop`

```c
aead_status aead_rc4_init     (aead_rc4_ctx *ctx, const uint8_t *key, size_t key_len);
aead_status aead_rc4_init_drop(aead_rc4_ctx *ctx, const uint8_t *key,
                               size_t key_len, uint32_t drop);
```

| 项 | 说明 |
| --- | --- |
| `key_len` | 1..256 |
| `drop` | 丢弃的前导密钥流字节数（RC4-drop-n）；常用 768 与 3072 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_KEY_LEN` |
| 代价 | `O(drop)`；`drop` 必须能放进 32 位 |

`aead_rc4_init_drop` **不会**让 RC4 变安全。它只消除一个已知偏差，不改变 RC4 被禁止
的根本原因。

---

## `aead_rc4_crypt`

```c
aead_status aead_rc4_crypt(aead_rc4_ctx *ctx, const uint8_t *in, size_t len, uint8_t *out);
```

| 项 | 说明 |
| --- | --- |
| 作用 | 将 `len` 字节密钥流异或进 `in`，写 `out`；推进状态 |
| 返回 | `AEAD_OK` |
| 错误 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_OVERLAP` |
| 原地 | 支持精确 `out == in`；部分重叠为 `AEAD_ERR_OVERLAP` |
| 线程安全 | 否——上下文可变 |

---

## `aead_rc4_keystream`

```c
aead_status aead_rc4_keystream(aead_rc4_ctx *ctx, uint8_t *out, size_t len);
```

把 `len` 字节原始密钥流写入 `out` 并推进状态。用于 KAT 以及自行组合密钥流的调用方。

---

## `aead_rc4_clear`

```c
void aead_rc4_clear(aead_rc4_ctx *ctx);
```

清零状态。对 `NULL` 安全、重复调用安全。

---

## `aead_rc4`（一次性）

```c
aead_status aead_rc4(const uint8_t *key, size_t key_len, uint32_t drop,
                     const uint8_t *in, size_t len, uint8_t *out);
```

便捷封装：带 `drop` 初始化、异或、清零。**已弃用且不安全**；存在只是为了让遗留
测试向量有一行入口。

正确性由 RFC 6229 的六组密钥流向量钉死。
