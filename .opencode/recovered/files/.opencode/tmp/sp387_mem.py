import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP387：`aead_memxor` 定位与调用点/契约复核——`src/` 0 调用；\n'
    '  测试 5 处（含自异或、NULL 组合）；`include/aead/aead_common.h:436`\n'
    '  公开 API（非死代码）。**无缺陷**。build/SP387-MEMXOR-CALLSITE-CONTRACT.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP387 — aead_memxor 定位与调用点/契约复核
**排查**：SP386 同族候选——`aead_memxor`。
**结论**：`src/` 0 调用；测试 5 处（含自异或、NULL 组合）；
`include/aead/aead_common.h:436` 公开 API（非死代码）。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP387-MEMXOR-CALLSITE-CONTRACT.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

