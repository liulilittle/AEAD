# SP417 — `aead_cpu_detect` 架构分派完整性审查

## 背景

SP416 候选——`aead_cpu_detect` 的架构分派。

## 一、排查结论

- **`aead_cpu_detect`**（`src/core/aead_cpu.c`）：
  - 8 个架构分支 + `#else` 兜底（`*features = 0`）；
  - x86（`AEAD_CPU_ARCH_X86`）、aarch64/ARM64、arm32、
    `AEAD_CPU_ARCH_ARM`、RISCV64、PPC64LE、S390X、MIPS64、
    LOONGARCH；
- **定义对应**：8 个 `aead_detect_*` 定义，9 处调用（`arm` 在
  aarch64/ARM64 与 `AEAD_CPU_ARCH_ARM` 两分支复用）；
- **0 缺失**：所有调用均有定义；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证各 `aead_detect_*` 内部的 CPUID/auxv 解析（SP368 已确认
  x86 位映射）；
- 未验证 `AEAD_CPU_ARCH_*` 宏的定义位置（可能由构建系统注入）。
