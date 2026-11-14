# SP435 — `aead_cpu_pick_best` 选择逻辑审查

## 背景

SP434 候选——CPU 后端选择逻辑。

## 一、排查结论

- **`aead_cpu_pick_best`**（`src/core/aead_cpu.c`）：
  - 优先级链 12 项：GFNI > AVX512 > VAES > AVX2 > NEON > LOONGARCH >
    MIPS64 > S390X > PPC64LE > RISCV64 > AESNI > SOFT；
  - 每项双重守卫：`aead_cpu_supports(features, b) && aead_backend_has_table(b)`；
  - 兜底 `AEAD_BACKEND_SOFT`；
- **枚举对齐**（`include/aead/aead_common.h:254-273`）：
  - 14 项：AUTO=0, SOFT=1, AESNI=2, AVX2=3, VAES=4, AVX512=5, GFNI=6,
    NEON=7, RISCV64=8, PPC64LE=9, S390X=10, MIPS64=11, LOONGARCH=12, COUNT=13；
  - pick_best 12 项 = 全部非 AUTO/COUNT 后端，**0 缺失 0 多余**；
- **`aead_cpu_supports`**：12 分支（SOFT + 10 硬件 + default 0），
  与 pick_best 顺序一致；
- **`aead_backend_has_table`**：`g_backend_tables[id] != NULL`，
  越界（`id >= TABLE_LEN`）返回 0；
- **`aead_cpu_init`**：CAS UNINIT→BUSY→READY + 无锁等待（另一线程
  检测中时自旋读状态）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_cpu_detect` 的平台分支（各架构 CPUID 路径）；
- 未验证 `aead_cpu_apply_env` 的 `AEAD_FORCE_BACKEND` 交互（SP413 已覆盖）；
- 未验证 `g_backend_tables` 的 14 槽与枚举对齐（SP426 已覆盖）。
