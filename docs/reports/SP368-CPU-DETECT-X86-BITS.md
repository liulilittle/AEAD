# SP368 — `aead_cpu_detect` 架构分派与 x86 特性位映射审查

## 背景

SP367 同族——审查 `aead_cpu_detect`（`src/core/aead_cpu.c:779-802`）的架构
分派，以及 `aead_detect_x86`（`:103-196`）的 CPUID 位映射与 OS 状态门控。

## 一、排查结论

- **架构分派**（`:779-802`）：x86 → `aead_detect_x86`；aarch64/ARM →
  `aead_detect_arm`；arm32 → `aead_detect_arm32`；RISC-V/PPC/s390x/MIPS/
  LoongArch → 各自 detect；未知 → `*features = 0`；
- **x86 位映射**（`sp368_scan2.py`）：17 个特性位全部与 Intel SDM 一致
  （AESNI=25、PCLMUL=1、SSSE3=9、SSE41=19、AVX2=5、VAES=9、VPCLMUL=10、
  GFNI=8、AVX512F=16、AVX512VL=31、AVX512BW=30、SHA=29、BMI=3、BMI2=8、
  ADX=19、AVX512IFMA=21）；
- **OS 状态门控**：AVX/AVX2/VAES/VPCLMUL/GFNI 要求 `ymm_ok`；
  AVX512F/VL/BW/IFMA 要求 `zmm_ok`；其余无门控——**0 违规**；
- **XCR0 检查**：`ymm_ok = osxsave && (xcr0 & 0x06) == 0x06`；
  `zmm_ok = ymm_ok && (xcr0 & 0xE0) == 0xE0`（bits 1/2/5/6/7）；
- **测试覆盖**（`tests/soft/test_core_utils.c:606-634`）：
  - `core_cpu_and_backend_selection`：`cpu_init` 幂等、`cpu_has(0)`=1、
    `cpu_has(0x80000000)`=0、best 非 AUTO、SOFT 可用；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证非 x86 架构 detect 函数（需交叉构建）；
- 未验证 XGETBV 在虚拟化环境下的行为（需真实 Hypervisor）。
