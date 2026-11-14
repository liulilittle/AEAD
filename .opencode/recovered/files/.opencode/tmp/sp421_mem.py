import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP421：`aead_cpu_has` mask 语义——`mask==0`→1；否则全包含；\n'
    '  20+ 处调用（位或组合）。**无缺陷**。build/SP421-CPU-HAS-MASK.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP421 — aead_cpu_has 的 mask 语义审查
**排查**：SP420 候选——`aead_cpu_has` 的位掩码语义。
**结论**：`mask==0`→1；否则全包含；20+ 处调用（位或组合）。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP421-CPU-HAS-MASK.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

