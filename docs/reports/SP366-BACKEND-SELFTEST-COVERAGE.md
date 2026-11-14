# SP366 — `aead_backend_selftest` 覆盖与架构守卫审查

## 背景

SP365 同族——审查 `aead_backend_selftest`（`src/core/aead_core.c:473-514`）
的 switch 覆盖、架构守卫与 `aead_selftest_all` 的遍历顺序。

## 一、排查结论

- **switch 覆盖**：13/13（SOFT + AUTO + 11 加速后端）+ default；
- **架构守卫**：
  - `NO_GUARD` → SOFT/AUTO（SOFT 无条件自测，AUTO→`INVALID_ARG`）；
  - `AEAD_ARCH_ARM64` → NEON（先查 `available`）；
  - `AEAD_ARCH_X86_64` → AESNI/AVX2/VAES/AVX512/GFNI（共用 `aead_x86_selftest`）；
  - `AEAD_ARCH_RISCV64 || PPC64LE || S390X || MIPS64 || LOONGARCH64` →
    5 个 SP4 后端（先查 `available`，共用 `aead_sp4_selftest`）；
  - `default` → 查 `available` 后 `NOT_SUPPORTED`（不误导 `OK`）；
- **`aead_selftest_all`**（`src/core/aead_init.c:80-113`）：12 项顺序
  （SOFT→AESNI→...→LOONGARCH），跳过未编译/不可用，全不运行时
  `NOT_SUPPORTED`；
- **`aead_init`**（`src/core/aead_init.c:51-68`）：CAS 单次初始化 + best
  自测，`NOT_SUPPORTED` 回退 SOFT 自测；
- **测试覆盖**：`tests/api/test_api_core.c:57-58`（`aead_selftest_all`）、
  `tests/arm/test_arm_backend.c:473-475`（`aead_arm_selftest`）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证各架构 selftest 的 KAT 向量正确性（需交叉构建/硬件）；
- 未验证 `aead_x86_selftest`/`aead_sp4_selftest` 的内部实现。
