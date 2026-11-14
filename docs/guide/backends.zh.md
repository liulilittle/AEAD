# 后端与 CPU 特性 / Backends and CPU features

简体中文 | [English](backends.en.md)

---

## 三级回退阶梯 / The fallback ladder

本库在 x86-64 上有 6 个后端，AArch64 上有 1 个，另有一个永远可用的便携后端。
每个后端是一张**编译期初始化的只读 vtable**；上下文在 init 时锁存一个具体的
后端 id。

| 后端 | 平台 | 需要的 CPU 特性 | 说明 |
| --- | --- | --- | --- |
| `AEAD_BACKEND_SOFT` | 全部 | 无 | 便携 C99，**永远可用** |
| `AEAD_BACKEND_AESNI` | x86-64 | AES-NI + PCLMUL + SSE4.1 | |
| `AEAD_BACKEND_AVX2` | x86-64 | + AVX2 | |
| `AEAD_BACKEND_VAES` | x86-64 | + VAES + VPCLMULQDQ | |
| `AEAD_BACKEND_AVX512` | x86-64 | + AVX-512F/VL/BW | |
| `AEAD_BACKEND_GFNI` | x86-64 | + GFNI | SM4 与 GHASH 的最快路径 |
| `AEAD_BACKEND_NEON` | AArch64 | crypto 扩展 + NEON | |

**注意**：`AEAD_BACKEND_AUTO`（值为 0）只是**请求值**。上下文**总是**锁存一个
具体后端；`aead_key_backend()` 永不返回 `AUTO`。

---

## 分派规则（规范）

| 编号 | 内容 |
| --- | --- |
| D1 | 每个后端都是编译期初始化的只读 vtable。 |
| D2 | 上下文在 init 时锁存具体后端。 |
| D3 | 热路径 = 一次头部加载 + 一次索引加载 + 一次间接调用。无特性测试、无原子操作、无锁。 |
| D4 | 检测每进程一次，用 release-store / acquire-load 发布。 |
| D5 | 改变偏好只影响之后创建的上下文。 |
| D6 | **没有静默回退**：强制不可用后端是错误。 |
| D7 | 每个后端必须通过与 SOFT 相同的 KAT 与 parity 套件。 |
| D8 | 测试可证明某后端的内核真的运行了（每内核计数器、poison 后端、汇编审计）。 |
| D9 | 无 ifunc，无构造函数顺序依赖，无 dlopen 探测。 |
| D10 | 默认构建**从不**读环境变量。 |

**D6 是最重要的一条**：如果你强制 `AEAD_BACKEND_VAES` 而 CPU 不支持，你得到
`AEAD_ERR_BACKEND_UNAVAILABLE`，不是"悄悄回退到 soft 然后继续"。静默回退会让
一个安全假设（"我用的是常数时间路径"）静默失效。

---

## CPU 特性表

| 位 | 宏 | 含义 |
| --- | --- | --- |
| `0x00000001` | `AEAD_CPU_AESNI` | x86 AES-NI |
| `0x00000002` | `AEAD_CPU_PCLMUL` | x86 PCLMULQDQ |
| `0x00000004` | `AEAD_CPU_SSSE3` | x86 SSSE3 |
| `0x00000008` | `AEAD_CPU_SSE41` | x86 SSE4.1 |
| `0x00000010` | `AEAD_CPU_AVX` | x86 AVX + OSXSAVE + XCR0.YMM |
| `0x00000020` | `AEAD_CPU_AVX2` | x86 AVX2 |
| `0x00000040` | `AEAD_CPU_VAES` | x86 VAES |
| `0x00000080` | `AEAD_CPU_VPCLMUL` | x86 VPCLMULQDQ |
| `0x00000100` | `AEAD_CPU_GFNI` | x86 GFNI |
| `0x00000200` | `AEAD_CPU_AVX512F` | x86 AVX-512F |
| `0x00000400` | `AEAD_CPU_AVX512VL` | x86 AVX-512VL |
| `0x00000800` | `AEAD_CPU_AVX512BW` | x86 AVX-512BW |
| `0x00001000` | `AEAD_CPU_SHA` | x86 SHA-NI |
| `0x00002000` | `AEAD_CPU_NEON` | AArch64 Advanced SIMD |
| `0x00004000` | `AEAD_CPU_ARM_AES` | AArch64 FEAT_AES |
| `0x00008000` | `AEAD_CPU_ARM_PMULL` | AArch64 FEAT_PMULL |
| `0x00010000` | `AEAD_CPU_ARM_SHA2` | AArch64 FEAT_SHA256 |

**AVX 与 AVX-512 的位包含 OS 支持检查**：仅有 CPUID 位是不够的，还需要
`XGETBV` 确认操作系统保存了 YMM/ZMM 状态。否则一个 AVX 指令会触发 #UD。
头文件把这一点写进注释，因为漏掉它会在某些虚拟化环境里崩溃。

---

## 内省 / Introspection

```c
#include <aead/aead.h>

printf("features: 0x%08x\n", (unsigned)aead_cpu_features());

printf("best: %s\n", aead_backend_name(aead_backend_best()));

if (aead_cpu_has(AEAD_CPU_AESNI)) { /* AES-NI 可用 */ }
if (aead_cpu_has(AEAD_CPU_GFNI))  { /* GFNI 可用（SM4 最快路径） */ }

/* 组合检查：每一位都必须存在 */
if (aead_cpu_has(AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL | AEAD_CPU_AVX512BW)) {
    /* AVX-512 完全可用 */
}

/* mask == 0 返回 1（契约） */
assert(aead_cpu_has(0) == 1);
```

可编译示例：`docs/snippets/snippet_backends.c`。

### CPU 信息

```c
aead_cpu_info info;
if (aead_cpu_get_info(&info) == AEAD_OK) {
    printf("%s (%s) family %u model %u stepping %u\n",
           info.vendor, info.brand,
           (unsigned)info.family, (unsigned)info.model, (unsigned)info.stepping);
}
```

**仅诊断用，从不用于分派。** 分派只看 `aead_cpu_features()`。

---

## `available` 与 `compiled` 是两个不同的问题

```c
if (aead_backend_available(AEAD_BACKEND_VAES) &&
    aead_backend_compiled(AEAD_BACKEND_VAES)) {
    /* 既编入了，本 CPU 也能跑 */
}
```

| 情形 | `available` | `compiled` |
| --- | --- | --- |
| VAES 代码在 Nehalem 上 | 0 | 1 |
| `-DAEAD_ARCH_X86_64=OFF` 但 CPU 支持 AVX2 | 1 | 0 |
| SOFT | 1 | 1 |

**两者都必须为真才能使用。**

---

## 强制后端 / Forcing a backend

```c
/* 强制便携后端（确定性构建、常数时间验证） */
aead_status st = aead_backend_force(AEAD_BACKEND_SOFT);
if (st != AEAD_OK) {
    /* 理论上不会发生：SOFT 永远允许 */
}

/* 之后创建的所有上下文都用 SOFT */
aead_key k;
aead_key_init(&k, AEAD_CIPHER_AES_128, key_bytes, 16);
assert(aead_key_backend(&k) == AEAD_BACKEND_SOFT);

/* 清除覆盖 */
aead_backend_force(AEAD_BACKEND_AUTO);
```

### 强制一个不可用的后端

```c
st = aead_backend_force(AEAD_BACKEND_AVX512);
if (st == AEAD_ERR_BACKEND_UNAVAILABLE) {
    /* CPU 不支持或未编入。不会静默回退。 */
}
```

**这就是 D6 的体现。** 一个静默回退会让"我用的是 AVX-512 路径"这个假设静默
失效，而那可能是一个安全或性能上的关键假设。

### 线程语义

`aead_backend_force` 是**一个原子字**，在上下文 init 时读一次。

- 与变更**并发创建**的上下文观察到旧值或新值，两者都有效，都不会被撕裂。
- 已经存在的上下文**不受影响**（D5）。

---

## 用 per-context 后端而非全局强制

比全局强制更好的是在 `aead_key_init_ex()` 里直接指定：

```c
aead_key k;
aead_status st = aead_key_init_ex(&k, AEAD_CIPHER_AES_256, key_bytes, 32,
                                  AEAD_BACKEND_VAES);
if (st == AEAD_ERR_BACKEND_UNAVAILABLE) {
    /* 回退到你自己的选择，而不是库替你决定 */
}
```

这样每个上下文独立，不受其他线程的全局状态影响。

---

## 自检 / Self-test

```c
/* 可选：在启动时运行所有已编入后端的 KAT */
if (aead_selftest_all() != AEAD_OK) {
    /* 某个后端的 KAT 失败：CPU 损坏或后端被错误编译 */
}

/* 或只测一个 */
if (aead_backend_selftest(AEAD_BACKEND_GFNI) != AEAD_OK) {
    /* ... */
}
```

**为什么这重要**：微码更新或 hypervisor 缺陷可以产生一个"指令存在但结果错误"
的 CPU。KAT 是唯一能在现场部署启动时证明加速路径正确执行的机制。

---

## 测试钩子（仅 `AEAD_ENABLE_TEST_HOOKS`）

```c
/* 编译时加 -DAEAD_ENABLE_TEST_HOOKS */
const uint64_t *counts = aead_backend_use_counts();
printf("vaes kernel invocations: %llu\n",
       (unsigned long long)counts[AEAD_BACKEND_VAES]);
```

计数器在**每个内核体内**递增，不是在上下文创建时，所以一个锁存了 VAES 却
调用便携内核的分派器**不会**递增 VAES 项。

**默认构建**：`aead_backend_use_counts()` 的声明存在（API 冻结修正 A1），但
没有插桩，所以每项保持为零。这是正确的而不是缺陷：计数器是测试观测通道，
在生产环境里保持活跃意味着每次块调用一次原子 RMW。

`AEAD_BACKEND_POISON` 只在钩子启用时定义，所以提及它的代码在默认构建里
**无法编译**——这是有意的。

---

## 性能阶梯（实测）

本机（AMD Ryzen 9 7945HX，WSL2，64 KiB，TSC cpb）：

| 操作 | soft | aesni | avx2 | vaes | avx512 | gfni |
| --- | --- | --- | --- | --- | --- | --- |
| AES-CTR | 2700 | 0.24 | 0.38 | 0.34 | **0.14** | 0.14 |
| SM4-CTR | 24.1 | 22.8 | 22.7 | 22.5 | 23.3 | **3.49** |
| GHASH（内核） | 332 | 0.46 | 0.45 | 0.50 | **0.25** | 0.25 |

**注意**：这些是**内核**数字，来自 `bench_x86`。公开的一次性 `aead_ghash()`
不走分派表，实测约 326 cpb；AES-GCM 也受此影响，实测约 319 cpb。详见
[performance.md](../performance.md) 的"已知缺口"一节。

---

## 后端选择建议

| 需求 | 建议 |
| --- | --- |
| 最大性能 | 不干预，让 `AUTO` 选最佳 |
| 确定性构建（可复现） | `aead_backend_force(AEAD_BACKEND_SOFT)` |
| 常数时间 SM4 | 确认 `aead_key_backend()` 是 `GFNI` 或 `NEON`；否则强制并检查错误码 |
| 启动时证明正确性 | `aead_selftest_all()` |
| 每上下文独立控制 | `aead_key_init_ex()`，不用全局强制 |

---

## 另见

- [`aead_cpu.h`](../api/aead_cpu.zh.md) — 每个函数的完整参考
- [security.zh.md](security.zh.md) — 常数时间保证
- [performance.md](../performance.md) — 完整性能数据
- `docs/snippets/snippet_backends.c` — 可编译示例
