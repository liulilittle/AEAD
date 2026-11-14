import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP368：`aead_cpu_detect` 架构分派与 x86 特性位映射审查——\n'
    '  17 个特性位全部与 Intel SDM 一致；OS 状态门控 0 违规（ymm/zmm）；\n'
    '  XCR0 检查正确；架构分派完整；测试覆盖 `test_core_utils.c:606-634`。\n'
    '  **无缺陷**。build/SP368-CPU-DETECT-X86-BITS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP368 — aead_cpu_detect 架构分派与 x86 特性位映射审查
**排查**：SP367 同族——`aead_cpu_detect` 架构分派 + `aead_detect_x86` 位映射。
**结论**：17 个特性位全部与 Intel SDM 一致；OS 状态门控 0 违规（ymm/zmm）；
XCR0 检查正确；架构分派完整；测试覆盖 `test_core_utils.c:606-634`。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP368-CPU-DETECT-X86-BITS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

