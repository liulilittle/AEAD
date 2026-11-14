# SP445 — `aead_cpu_detect` 平台分支审查

## 背景

SP444 候选——CPU 检测平台分支。

## 一、排查结论

- **`aead_cpu_detect`**（`src/core/aead_cpu.c`）：
  - 9 分支：X86 / ARM64 / ARM32 / ARM / RISCV64 / PPC64LE /
    S390X / MIPS64 / LOONGARCH + default `*features = 0`；
- **8 个 `AEAD_CPU_ARCH_*` 宏** + 8 个 detect 函数全部存在；
- **死代码**：`AEAD_CPU_ARCH_ARM` 分支（第 4 分支）不可达：
  - aarch64 由分支 2（`__aarch64__`）处理；
  - arm32 由分支 3（`__arm__`）处理；
  - 宏 `AEAD_CPU_ARCH_ARM` 仅在上述两种情况下定义；
  - 故分支 4 永不触发（无害，但为死代码）；
- **结论**：**无功能缺陷**；1 处死代码（`AEAD_CPU_ARCH_ARM` 分支）。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证各 detect 函数的 CPUID/HWCAP 解析（需各架构硬件）；
- 未验证 `AEAD_CPU_ARCH_X86` 包含 i386（32 位 x86）的意图；
- 未验证 default 分支（未知架构）的 `*features = 0` 是否被测试覆盖。
