import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-695 aead_cpu_detect 架构分派与 x86 特性位映射审查
[排查] SP367 同族——`aead_cpu_detect` 架构分派 + `aead_detect_x86` 位映射。
[结论] 无缺陷——17 个特性位全部与 Intel SDM 一致；OS 状态门控 0 违规
      （ymm/zmm）；XCR0 检查正确；架构分派完整；测试覆盖完整。
[判据] CPUID 位号须与 Intel SDM 一致；AVX/AVX2/VAES/VPCLMUL/GFNI 须要求
      可用 YMM 状态；AVX512 须要求 ZMM 状态。
[实测] 17/17 位号 OK；门控 0 违规。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_detect_x86` maps all 17 feature bits to their correct CPUID "
    "positions and gates them correctly: AVX/AVX2/VAES/VPCLMUL/GFNI require "
    "`ymm_ok`, AVX512F/VL/BW/IFMA require `zmm_ok`, and the rest need no OS "
    "state.** A wrong bit number or a missing OS-state gate dispatches a kernel "
    "the OS cannot run — verify the mapping against the Intel SDM and the "
    "gating against XCR0, not against the feature name (SP368, D-695).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

