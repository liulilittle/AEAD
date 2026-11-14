import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP426：`aead_ops_for` 分派——越界/NULL→soft_ops；指针数组\n'
    '  14 槽（AUTO+13 后端）；38 处调用；never NULL 契约符合。\n'
    '  **无缺陷**。build/SP426-OPS-FOR-DISPATCH.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP426 — aead_ops_for 分派逻辑审查
**排查**：SP425 候选——`aead_ops_for` 的分派与 NULL 回退。
**结论**：越界/NULL→soft_ops；指针数组 14 槽（AUTO+13 后端）；
38 处调用；never NULL 契约符合。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP426-OPS-FOR-DISPATCH.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

