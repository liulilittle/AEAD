import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP423：`aead_init` CAS 状态机——UNINIT/BUSY/OK/FAIL；CAS 单次\n'
    '  初始化 + 等待循环；`NOT_SUPPORTED` 回退 SOFT。**无缺陷**。\n'
    '  build/SP423-INIT-CAS-STATE-MACHINE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP423 — aead_init 的 CAS 状态机完整性审查
**排查**：SP422 候选——`aead_init` 的状态机。
**结论**：UNINIT/BUSY/OK/FAIL；CAS 单次初始化 + 等待循环；
`NOT_SUPPORTED` 回退 SOFT。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP423-INIT-CAS-STATE-MACHINE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

