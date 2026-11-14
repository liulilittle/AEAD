# SP416 — `aead_cpu_supports` 位映射完整性审查

## 背景

SP415 候选——`cpu_supports` 的后端分支与位映射。

## 一、排查结论

- **`aead_cpu_supports`**（`src/core/aead_cpu.c`）：
  - 12 cases + default（`AUTO`/out-of-range → 0）；
  - 每 case 用位掩码精确判定（`(features & REQ) == REQ`）；
- **覆盖**：12/12 非 AUTO 后端全覆盖，0 遗漏/0 多余；
- **x86 依赖链**：
  - `AESNI` ← `AESNI|PCLMUL|SSE41`；
  - `AVX2` ← `AVX2|AESNI|PCLMUL`；
  - `VAES` ← `AVX2|VAES|AESNI|PCLMUL`（蕴含 AVX2）；
  - `AVX512` ← `AVX512F/VL/BW|VAES|VPCLMUL`（VAES 蕴含 AVX2）；
  - `GFNI` ← `GFNI|AVX512F/VL/BW|VAES|VPCLMUL`；
- **特殊分支**：`MIPS64` 由 `has_table` 判定（非 MSA 位，注释说明
  qemu 环境）；`PPC64LE` 要求 VSX+CRYPTO（注释说明 SM4 间隙为
  刻意设计）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `AEAD_CPU_*` 位的实际数值（SP368 已确认 17 位与 SDM 一致）；
- 未验证 `MIPS64` 的 `has_table` 分支在非 MIPS 构建下返回 0（注释断言）。
