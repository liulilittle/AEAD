import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP413：`aead_backend_resolve` env 交互完整性——优先级链\n'
    '  poison→env→requested→forced→best→soft；14/14 向量正确。\n'
    '  **无缺陷**。build/SP413-BACKEND-RESOLVE-ENV.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP413 — aead_backend_resolve 的 env 交互完整性审查
**排查**：SP412 候选——`resolve` 与 env 的优先级链。
**结论**：优先级链 poison→env→requested→forced→best→soft；
14/14 向量正确。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP413-BACKEND-RESOLVE-ENV.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

