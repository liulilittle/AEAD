import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP363：CPU 能力谓词覆盖审查（cpu_supports/pick_best/cpu_has）——\n'
    '  `aead_cpu_supports` 12/12 覆盖（AUTO→default 0 正确）；`pick_best` 12 项\n'
    '  顺序无遗漏/重复；`cpu_has` mask==0→1、否则全位检查；`available`/`compiled`\n'
    '  边界正确；测试覆盖完整。**无缺陷**。build/SP363-CPU-SUPPORTS-COVERAGE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP363 — CPU 能力谓词覆盖审查（cpu_supports / pick_best / cpu_has）
**排查**：SP362 同族——`aead_cpu_supports`/`aead_cpu_pick_best`/`aead_cpu_has`。
**结论**：`aead_cpu_supports` 12/12 覆盖（AUTO→default 0 正确）；`pick_best`
12 项顺序无遗漏/重复；`cpu_has` mask==0→1、否则全位检查；`available`/`compiled`
边界正确；测试覆盖完整。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP363-CPU-SUPPORTS-COVERAGE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

