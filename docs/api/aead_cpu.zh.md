# `aead_cpu.h` — CPU 检测、后端选择、测试钩子

[English](aead_cpu.en.md) | 简体中文

---

## 分派规则（规范）

| 编号 | 内容 |
| --- | --- |
| D1 | 每个后端都是编译期初始化的只读 vtable。 |
| D2 | 上下文在 init 时锁存具体后端；**永不**是 `AEAD_BACKEND_AUTO`。 |
| D3 | 热路径是：从上下文头部一次加载 + 从只读表一次索引加载 + 一次间接调用。**没有特性测试、没有原子操作、没有锁。** |
| D4 | 检测每个进程运行一次，用 release-store / acquire-load 对发布。 |
| D5 | 改变偏好只影响**之后创建**的上下文。 |
| D6 | **没有静默回退**：强制一个不可用的后端是错误。 |
| D7 | 每个后端必须通过与 SOFT 相同的 KAT 与 parity 测试套件。 |
| D8 | 测试可以证明某个后端的**内核**真的运行了：每内核计数器、poison 后端、soft 目标的汇编审计。 |
| D9 | 不用 ifunc，不依赖构造函数顺序，不用 dlopen 探测。 |
| D10 | 默认构建**从不**读环境变量；一个可被攻击者设置、能降级密码学的环境变量是漏洞，不是特性。 |

---

## CPU 特性位

| 值 | 名称 | 含义 |
| --- | --- | --- |
| `0x00000001` | `AEAD_CPU_AESNI` | x86 AES-NI |
| `0x00000002` | `AEAD_CPU_PCLMUL` | x86 PCLMULQDQ |
| `0x00000004` | `AEAD_CPU_SSSE3` | x86 SSSE3 |
| `0x00000008` | `AEAD_CPU_SSE41` | x86 SSE4.1 |
| `0x00000010` | `AEAD_CPU_AVX` | x86 AVX + OSXSAVE + XCR0.YMM |
| `0x00000020` | `AEAD_CPU_AVX2` | x86 AVX2（蕴含 AVX 可用） |
| `0x00000040` | `AEAD_CPU_VAES` | x86 VAES |
| `0x00000080` | `AEAD_CPU_VPCLMUL` | x86 VPCLMULQDQ |
| `0x00000100` | `AEAD_CPU_GFNI` | x86 GFNI |
| `0x00000200` | `AEAD_CPU_AVX512F` | x86 AVX-512F + XCR0 opmask/ZMM |
| `0x00000400` | `AEAD_CPU_AVX512VL` | x86 AVX-512VL |
| `0x00000800` | `AEAD_CPU_AVX512BW` | x86 AVX-512BW |
| `0x00001000` | `AEAD_CPU_SHA` | x86 SHA-NI |
| `0x00002000` | `AEAD_CPU_NEON` | AArch64 Advanced SIMD |
| `0x00004000` | `AEAD_CPU_ARM_AES` | AArch64 FEAT_AES |
| `0x00008000` | `AEAD_CPU_ARM_PMULL` | AArch64 FEAT_PMULL |
| `0x00010000` | `AEAD_CPU_ARM_SHA2` | AArch64 FEAT_SHA256 |

---

## `aead_cpu_init`

```c
aead_status aead_cpu_init(void);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | 无 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_INTERNAL`（极少数严格 C99 无原子操作平台上的初始化失败） |
| 线程安全 | 是。幂等 |
| 常数时间 | 不适用 |

在 C11 以及带 `__atomic` 内建或 MSVC interlocked intrinsics 的编译器上，本函数
是无锁的（CAS + release/acquire）。在没有原子操作的严格 C99 编译器上，构建要
求定义 `AEAD_SINGLE_THREADED_INIT`，且必须在创建任何线程之前调用
`aead_cpu_init()`；头文件明示这一点，而不是假装不存在。

---

## `aead_cpu_features`

```c
uint32_t aead_cpu_features(void);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | 原始特性位；**首次 init 之后不可变** |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 是 |

## `aead_cpu_has`

```c
int aead_cpu_has(uint32_t mask);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `mask` — 特性位掩码 |
| 返回 | `mask` 中每一位都存在时返回非零。**`mask == 0` 返回 1** |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 是 |

---

## 后端查询

### `aead_backend_best`

```c
aead_backend aead_backend_best(void);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | 本 CPU 的最佳后端。**永不返回 `AEAD_BACKEND_AUTO`** |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 是 |

### `aead_backend_available`

```c
int aead_backend_available(aead_backend backend);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | 本 CPU 能运行该后端时返回 1（`AEAD_BACKEND_SOFT` 总是返回 1） |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 是 |

### `aead_backend_compiled`

```c
int aead_backend_compiled(aead_backend backend);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | 本构建包含该后端的代码时返回 1 |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 是 |

**`available` 与 `compiled` 是两个不同的问题**：一个后端可能编入了但本 CPU
跑不了（例如 VAES 代码在 Nehalem 上），也可能本 CPU 支持但没编入（例如
`-DAEAD_ARCH_X86_64=OFF`）。两者都必须为真才能使用。

### `aead_backend_name`

```c
const char *aead_backend_name(aead_backend backend);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | **永不为 NULL**：`"auto"`、`"soft"`、`"aesni"`、`"avx2"`、`"vaes"`、`"avx512"`、`"gfni"`、`"neon"`、`"unknown"` |
| 错误码 | 无 |
| 线程安全 | 是。静态存储 |
| 常数时间 | 不适用 |

### `aead_backend_from_name`

```c
aead_status aead_backend_from_name(const char *name, aead_backend *out);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `name` — `aead_backend_name()` 的拼写，大小写不敏感；`out` — 输出 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_NOT_SUPPORTED`（无法识别）。失败时 `*out` 不被修改 |
| 线程安全 | 是 |
| 常数时间 | 否（名称查找） |

---

## 全局强制

### `aead_backend_force`

```c
aead_status aead_backend_force(aead_backend backend);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `backend` — `AEAD_BACKEND_AUTO` 清除覆盖；`AEAD_BACKEND_SOFT` 总是允许；其他值只有编入且可用时才允许 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_BACKEND_UNAVAILABLE`（**永不静默回退**）、`AEAD_ERR_INVALID_ARG`（越界 id） |
| 线程安全 | 是。一个原子字，在上下文 init 时读一次。与变更并发创建的上下文观察到旧值或新值，两者都有效，都不会被撕裂 |
| 常数时间 | 是 |

### `aead_backend_forced`

```c
aead_backend aead_backend_forced(void);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | 当前强制指定的后端，或 `AEAD_BACKEND_AUTO` |
| 错误码 | 无 |
| 线程安全 | 是 |
| 常数时间 | 是 |

---

## 测试钩子

测试钩子是**选择性加入**的。在包含本头文件之前定义 `AEAD_ENABLE_TEST_HOOKS`
才能获得；默认构建不包含这些代码，所以 poison 后端与计数器表不会意外进入
发布二进制。

**刻意拒绝了反向开关**（`AEAD_NO_TEST_HOOKS`）：忘记写
`-DAEAD_NO_TEST_HOOKS` 会把 poison 后端与计数器表留在生产环境，同时增加攻击
面与体积，而且这个错误是静默的。忘记写选择性加入则会在链接期响亮地失败。

### `aead_backend_use_counts`

```c
const uint64_t *aead_backend_use_counts(void);
```

| 项目 | 说明 |
| --- | --- |
| 返回 | 按 `aead_backend` 索引的**每内核调用**计数器数组（`AEAD_BACKEND_COUNT` 项）。库拥有，调用方只读，永不释放 |
| 错误码 | 无 |
| 线程安全 | 是（读取可能撕裂，但只用于测试观测） |
| 常数时间 | 是 |

**本函数在所有构建里都有声明**（API 冻结修正 A1）。`src/core/aead_backend_hooks.c`
中的定义是无条件的，所以符号在每个构建里都存在。在没有
`AEAD_ENABLE_TEST_HOOKS` 的构建里没有编译任何插桩，所以每项都保持为零——
这是正确的而不是缺陷：计数器是测试观测通道，在生产环境里保持活跃意味着每次
块调用一次原子 RMW，只为回答只有测试才会问的问题。

计数器在**每个内核体内**递增，而不是在上下文创建时，所以一个锁存了 VAES 却
调用便携内核的分派器**不会**递增 VAES 项。

### `aead_backend_force_poison`（仅 `AEAD_ENABLE_TEST_HOOKS`）

```c
#define AEAD_BACKEND_POISON 0xFFu
aead_status aead_backend_force_poison(void);
```

poison 后端：一个超出正常范围的 id，每个内核都递增其计数器并返回
`AEAD_ERR_INTERNAL`。强制它的测试必须在第一次调用时观察到
`AEAD_ERR_INTERNAL`，这证明分派路径是活的、没有被绕过。

`AEAD_BACKEND_POISON` 只在钩子启用时定义，所以提及它的代码在默认构建里
**无法编译**。

---

## `aead_backend_selftest`

```c
aead_status aead_backend_selftest(aead_backend backend);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `backend` — 待测试的后端 |
| 返回 | 每个向量都匹配时返回 `AEAD_OK` |
| 错误码 | `AEAD_ERR_INTERNAL`（不匹配：CPU 损坏或后端被错误编译）、`AEAD_ERR_INVALID_ARG`（`AEAD_BACKEND_AUTO`，或枚举外的 id：没有可测的东西）、`AEAD_ERR_BACKEND_UNAVAILABLE`（CPU 跑不了）、`AEAD_ERR_NOT_SUPPORTED`（未编入） |
| 线程安全 | 是 |
| 常数时间 | 不适用 |

这是两种方案中唯一让**现场部署**能在启动时证明加速路径正确执行的机制，而这
正是微码或 hypervisor 缺陷产生的故障模式。

---

## CPU 信息（仅诊断；从不用于分派）

```c
typedef struct aead_cpu_info {
    char     vendor[13];
    char     brand[49];
    uint32_t family;
    uint32_t model;
    uint32_t stepping;
    uint32_t feature_bits;      /* the USABLE bits, after the XGETBV check */
    uint32_t reserved;
} aead_cpu_info;
```

### `aead_cpu_get_info`

```c
aead_status aead_cpu_get_info(aead_cpu_info *out);
```

| 项目 | 说明 |
| --- | --- |
| 参数 | `out` — 输出 |
| 返回 | `AEAD_OK` |
| 错误码 | `AEAD_ERR_NULL_PTR`、`AEAD_ERR_NOT_SUPPORTED`（非 x86 平台无 CPUID） |
| 线程安全 | 是 |
| 常数时间 | 不适用 |

---

## 另见

- [guide/backends.zh.md](../guide/backends.zh.md) — 三级回退阶梯与强制后端的实践
- [`aead_common.h`](aead_common.zh.md) — `aead_backend` 枚举
