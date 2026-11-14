# SP422 — `aead_backend_selftest`/`selftest_all` KAT 覆盖与架构守卫审查

## 背景

SP421 候选——后端自测的覆盖与守卫。

## 一、排查结论

- **`aead_backend_selftest`**（`src/core/aead_core.c:473-512`）：
  - `SOFT` → `aead_soft_selftest()`；
  - `AUTO` → `ERR_INVALID_ARG`；
  - `NEON`（仅 `AEAD_ARCH_ARM64`）→ available 检查 + `arm_selftest`；
  - `AESNI/AVX2/VAES/AVX512/GFNI`（仅 `AEAD_ARCH_X86_64`）→
    `x86_selftest(backend)`；
  - `RISCV64/PPC64LE/S390X/MIPS64/LOONGARCH`（对应架构宏）→
    available 检查 + `sp4_selftest`；
  - `default` → available 检查 + `ERR_NOT_SUPPORTED`；
- **`aead_selftest_all`**（`src/core/aead_init.c:80-113`）：
  - 遍历 12 后端（SOFT→...→LOONGARCH）；
  - 跳过 `!compiled || !available`；
  - 每个 KAT 失败 → `ERR_INTERNAL`；
  - `ran` 守卫（SOFT 恒在，注释说明）；
- **验证**：12/12 全覆盖、0 遗漏/0 多余/0 重复；守卫完整；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证各架构 `*_selftest` 的 KAT 向量内容（SP366 已确认架构守卫）；
- 未验证 `aead_arm_selftest`/`aead_x86_selftest` 的 per-backend 分派。
