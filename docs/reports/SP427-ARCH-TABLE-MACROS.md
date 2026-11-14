# SP427 — `AEAD_*_TABLE` 宏的条件编译行为审查

## 背景

SP426 未验证项——各架构表宏在非对应架构下的值。

## 一、排查结论

- **SP4 架构宏**（`src/core/aead_dispatch.c`）：
  - `AEAD_RISCV64_TABLE`：`#if AEAD_ARCH_RISCV64` → `&aead_riscv64_ops`；
    `#else` → `NULL`；
  - `AEAD_PPC64LE_TABLE`、`AEAD_S390X_TABLE`、`AEAD_MIPS64_TABLE`、
    `AEAD_LOONGARCH_TABLE`：同构（`#if`/`#else NULL`）；
- **NEON 宏**（3 分支）：
  - `AEAD_ARCH_ARM64` + `AEAD_ENABLE_TEST_HOOKS` →
    `&aead_neon_counted_ops`（计数 shim 表）；
  - `AEAD_ARCH_ARM64` 无 hooks → `&aead_neon_ops`；
  - 非 ARM64 → `NULL`；
- **计数表**（`:489-520`）：`aead_neon_counted_ops` 为
  `aead_neon_ops` 的逐槽包装（含 `note_use`），NULL 槽保持 NULL；
- **契约**：`aead_ops_for` 对 NULL 槽回退 `soft_ops`（SP426）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_neon_counted_ops` 的全部 24 槽与 `aead_neon_ops` 一一对应
  （SP418 已确认 NEON 计数调用存在）；
- 未验证 x86 表宏（`aead_aesni_ops` 等）的定义位置。
