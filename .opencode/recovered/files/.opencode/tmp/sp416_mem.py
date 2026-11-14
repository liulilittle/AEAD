import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP416：`aead_cpu_supports` 位映射——12/12 非 AUTO 后端全覆盖；\n'
    '  x86 依赖链单调（GFNI→AVX512→VAES→AVX2→AESNI）；MIPS64 由\n'
    '  `has_table` 判定。**无缺陷**。build/SP416-CPU-SUPPORTS-BITMAP.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP416 — aead_cpu_supports 位映射完整性审查
**排查**：SP415 候选——`cpu_supports` 的后端分支与位映射。
**结论**：12/12 非 AUTO 后端全覆盖；x86 依赖链单调（GFNI→AVX512→VAES→
AVX2→AESNI）；MIPS64 由 `has_table` 判定。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP416-CPU-SUPPORTS-BITMAP.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

