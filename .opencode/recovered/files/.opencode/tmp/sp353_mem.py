import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP353：`aead_memxor` 的 NULL 处理与重叠契约审查——NULL 先于循环；\n'
    '  契约明确不重叠（调用方责任）；`soft_core` PASS。**无缺陷**。\n'
    '  build/SP353-MEMXOR-NULL-AND-OVERLAP.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP353 — aead_memxor 的 NULL 处理与重叠契约审查
**排查**：SP352 同族——审查 `aead_memxor` 的 NULL 处理与边界。
**结论**：NULL 先于循环（不解引用）；契约明确 `dst`/`src` 不得重叠
（`aead_common.h:435`，调用方责任）；测试覆盖正常/dst==src/NULL；
`soft_core` PASS。**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP353-MEMXOR-NULL-AND-OVERLAP.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

