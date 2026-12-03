# `aead_sm4.h` — SM4 分组原语（GB/T 32907-2016）

[English](aead_sm4.en.md) | 简体中文

---

## 函数与常量

SM4 是 128 位分组密码，128 位密钥，32 轮。密钥调度位于 `aead_key`，所以一次
`aead_key_init()` 服务每个 SM4 模式与两个 SM4 AEAD 构造。

**密钥要求**：`key` 必须用 `AEAD_CIPHER_SM4` 初始化。其他密码得到
`AEAD_ERR_STATE`。

| 宏 | 值 |
| --- | --- |
| `AEAD_SM4_BLOCK_SIZE` | 16 |
| `AEAD_SM4_ROUNDS` | 32 |
| `AEAD_SM4_KEY_SIZE` | 16 |

---

## `aead_sm4_encrypt_block` / `aead_sm4_decrypt_block`

```c
aead_status aead_sm4_encrypt_block(const aead_key *key,
                                   const uint8_t *in, uint8_t *out);
aead_status aead_sm4_decrypt_block(const aead_key *key,
                                   const uint8_t *in, uint8_t *out);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `key` — 已初始化的 SM4 密钥上下文；`in` — 16 字节输入；`out` — 16 字节输出 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_OVERLAP`、`AEAD_ERR_STATE`（非 SM4 密钥）、`AEAD_ERR_CTX_CORRUPT`、`AEAD_ERR_ABI_MISMATCH`、`AEAD_ERR_BACKEND_UNAVAILABLE` |
| 就地 | `in == out` 支持；部分重叠是 `AEAD_ERR_OVERLAP` |
| 失败时 | `out` 不被触碰 |
| 线程安全 | 是（密钥调度只读） |
| 常数时间 | **取决于后端**。见下 |

### 常数时间警告

**SM4 便携路径使用查表 S-box，不是常数时间。** 表查找的地址依赖秘密数据
（轮状态），所以在共享缓存的机器上可以被缓存时序攻击观察到。只有以下路径是
常数时间：

- **GFNI**（x86-64，`AEAD_CPU_GFNI`）：用 `vgf2p8affineqb` 在寄存器里做
  S-box。
- **AArch64 SM4E**（`AEAD_CPU_ARM_AES` + SM4 扩展）：硬件指令。

在需要抗缓存时序攻击的场景中，必须确认 `aead_key_backend()` 返回
`AEAD_BACKEND_GFNI` 或 `AEAD_BACKEND_NEON`，或者用
`aead_backend_force()` 强制一个可用且常数时间的后端（不可用时会返回
`AEAD_ERR_BACKEND_UNAVAILABLE`，不会静默回退）。

**AES 便携路径无表**（M73 约束），是常数时间；SM4 便携路径则不是。这个不对称
是当前实现的已知状态，不是文档疏漏。

---

## `aead_sm4_encrypt_blocks` / `aead_sm4_decrypt_blocks`

```c
aead_status aead_sm4_encrypt_blocks(const aead_key *key,
                                    const uint8_t *in, uint8_t *out,
                                    size_t nblocks);
aead_status aead_sm4_decrypt_blocks(const aead_key *key,
                                    const uint8_t *in, uint8_t *out,
                                    size_t nblocks);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `in`/`out` — `nblocks * 16` 字节 |
| 返回 | `AEAD_OK` |
| 错误码 | 同单分组，外加 `AEAD_ERR_LENGTH_LIMIT`（溢出） |
| `nblocks == 0` | 成功空操作 |
| 就地 | 支持；部分重叠被拒绝 |
| 线程安全 | 是 |
| 常数时间 | 同单分组（取决于后端） |

---

## `aead_sm4_ecb_encrypt` / `aead_sm4_ecb_decrypt`

```c
aead_status aead_sm4_ecb_encrypt(const aead_key *key,
                                 const uint8_t *in, size_t len,
                                 uint8_t *out, size_t out_cap);
aead_status aead_sm4_ecb_decrypt(const aead_key *key,
                                 const uint8_t *in, size_t len,
                                 uint8_t *out, size_t out_cap);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `len` — 必须是 16 的非零倍数 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_INCOMPLETE_BLOCK`、`AEAD_ERR_INVALID_ARG`（`len == 0`）、`AEAD_ERR_BUFFER_TOO_SMALL` |
| 线程安全 | 是 |
| 常数时间 | 同单分组（取决于后端） |

**仅用于 KAT。** ECB 不是保密模式。

---

## 性能

SM4-CTR 的实测值（本机，64 KiB，TSC cpb）：

| 后端 | cpb | 相对 soft |
| --- | --- | --- |
| soft | 24.06 | 1.00x |
| AES-NI | 22.76 | 1.06x |
| AVX2 | 22.71 | 1.06x |
| VAES | 22.45 | 1.07x |
| AVX-512 | 23.27 | 1.03x |
| **GFNI** | **3.49** | **6.90x** |

只有 GFNI 路径显著更快，并且它是常数时间的。详见
[performance.md](../performance.md)。

---

## 另见

- [`aead_modes.h`](aead_modes.zh.md) — SM4 的 CBC/CFB/OFB/CTR
- [`aead_aead.h`](aead_aead.zh.md) — SM4-GCM、SM4-CCM
- [guide/security.zh.md](../guide/security.zh.md) — 常数时间保证
