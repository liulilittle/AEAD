# SP363 — CPU 能力谓词覆盖审查（cpu_supports / pick_best / cpu_has）

## 背景

SP362 同族——审查 `aead_cpu_supports`（能力集→backend 谓词）、`aead_cpu_pick_best`
（最优 backend 选择顺序）、`aead_cpu_has`（掩码语义）的覆盖与一致性。

## 一、排查结论

- **枚举**（`include/aead/aead_common.h:253-274`）：13 个 backend + COUNT；
- **`aead_cpu_supports`**（`src/core/aead_cpu.c:530-637`）：12/12 覆盖
  （`AUTO` 走 default→0，正确——`AUTO` 是请求值非上下文值）；
  - x86：AESNI/AVX2/VAES/AVX512/GFNI 各要求完整能力集；
  - ARM：NEON+ARM_AES+ARM_PMULL；
  - RISC-V/S390X/LoongArch：单能力位；
  - PPC64LE：VSX+CRYPTO（注释 `:575-596` 说明 SM4 不可达是设计意图）；
  - MIPS64：由**编译表**决定（注释 `:604-627` 说明 qemu 不报 MSA）；
- **`aead_cpu_pick_best`**（`src/core/aead_cpu.c:640-665`）：12 项顺序
  （GFNI→...→SOFT），无遗漏/重复；`AUTO` 不在顺序中（正确）；
- **`aead_cpu_has`**（`src/core/aead_cpu.c:859-868`）：`mask==0`→1（契约），
  否则 `(f & mask) == mask`（全部位存在）；
- **`aead_backend_available`**（`:878-890`）：`AUTO`→0、`SOFT`→1、其余
  `aead_cpu_supports`；
- **`aead_backend_compiled`**（`:892-895`）：`aead_backend_has_table`；
- **测试覆盖**：`tests/aead/test_backend_reachability.c:124-237`、
  `test_aead_backend_parity.c:109-372`、`test_irc_simd.c:291-531` 等；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_cpu_supports` 的 x86 能力集是否与实际 CPUID 检测一致
  （需运行期探测）；
- 未验证 PPC64LE 的 SM4 不可达是否在其他构建配置下可复现。
