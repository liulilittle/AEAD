# `aead_version.h` — 版本、ABI 修订、特性位

[English](aead_version.en.md) | 简体中文

---

## 宏

| 宏 | 值 | 说明 |
| --- | --- | --- |
| `AEAD_VERSION_MAJOR` | 1 | 主版本 |
| `AEAD_VERSION_MINOR` | 0 | 次版本 |
| `AEAD_VERSION_PATCH` | 0 | 补丁号 |
| `AEAD_VERSION_STRING` | `"1.0.0"` | 版本字符串 |
| `AEAD_ABI_VERSION` | 1 | **只在二进制不兼容变更时递增** |
| `AEAD_VERSION_MAKE(maj,min,pat)` | — | 打包为 `uint32_t` |
| `AEAD_VERSION_NUMBER` | `0x010000` | 打包后的版本号 |

`AEAD_ABI_VERSION` 只在以下情况递增：上下文大小缩小、枚举值改变含义、结构体
布局改变、签名改变。每个上下文在头部记录该值，所以不匹配会得到
`AEAD_ERR_ABI_MISMATCH`，而不是内存破坏。

---

## `aead_version_string`

```c
const char *aead_version_string(void);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | 无 |
| 返回 | **永不为 NULL**，如 `"1.0.0"`。静态存储 |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 不适用 |

## `aead_version_number`

```c
uint32_t aead_version_number(void);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | 链接进来的库的 `AEAD_VERSION_NUMBER` |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 是 |

## `aead_abi_version`

```c
uint32_t aead_abi_version(void);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | 链接进来的库的 `AEAD_ABI_VERSION` |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 是 |

## `aead_check_abi`

```c
aead_status aead_check_abi(void);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | 无 |
| 返回 | 运行时 ABI 修订等于 `AEAD_ABI_VERSION`，且头文件知道的每个已发布 `AEAD_*_BYTES` 都等于库自己的表时返回 `AEAD_OK` |
| 错误码 | 只返回 `AEAD_ERR_ABI_MISMATCH`；**永不返回其他值** |
| 线程安全 | 是 |
| 常数时间 | 是 |

**在 `main()` 中调用一次，在分配任何上下文之前。** 这是发现"头文件与库
版本不匹配"的唯一手段——否则这类错误会以内存破坏的形式出现。

---

## 特性位

`aead_features()` 的位。一位表示"本构建包含该能力"；**在本 CPU 上是否可用
是另一个问题**，由 `aead_cpu_has()` / `aead_backend_available()` 回答。

| 值 | 名称 |
| --- | --- |
| `0x00000001` | `AEAD_FEATURE_AES` |
| `0x00000002` | `AEAD_FEATURE_SM4` |
| `0x00000004` | `AEAD_FEATURE_CHACHA20` |
| `0x00000008` | `AEAD_FEATURE_XTS` |
| `0x00000010` | `AEAD_FEATURE_GCM` |
| `0x00000020` | `AEAD_FEATURE_CCM` |
| `0x00000040` | `AEAD_FEATURE_EAX` |
| `0x00000080` | `AEAD_FEATURE_OCB` |
| `0x00000100` | `AEAD_FEATURE_SIV` |
| `0x00000200` | `AEAD_FEATURE_GCM_SIV` |
| `0x00000400` | `AEAD_FEATURE_SHA256` |
| `0x00000800` | `AEAD_FEATURE_HKDF` |
| `0x00001000` | `AEAD_FEATURE_SIMD` |

## `aead_features`

```c
uint32_t aead_features(void);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | 本构建提供的能力掩码。**未知位必须被忽略** |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 是 |

---

## 另见

- [`aead_common.h`](aead_common.zh.md) — 状态码与上下文
- [`aead_cpu.h`](aead_cpu.zh.md) — CPU 能力与后端选择
