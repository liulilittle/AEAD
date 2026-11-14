import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP365：`aead_backend_resolve` 决策表穷举审查——576 组合 0 违规\n'
    '  （OK 时 out 永不为 AUTO/POISON、必在 compiled∩available；错误路径 out\n'
    '  恒 NULL）；分支优先级正确；测试覆盖报告通道。**无缺陷**。\n'
    '  build/SP365-BACKEND-RESOLVE-DECISION-TABLE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP365 — aead_backend_resolve 决策表穷举审查
**排查**：SP364 同族——`aead_backend_resolve` 分支优先级与不变式。
**结论**：576 组合（requested×forced×compiled×available×poison×env）0 违规；
分支优先级正确（NULL→init→poison→env→requested→force→best）；
测试覆盖报告通道与 force=soft。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP365-BACKEND-RESOLVE-DECISION-TABLE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

