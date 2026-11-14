import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP397：`one_block` 布尔语义与公开 API 对应——4 处调用与\n'
    '  `aes/sm4_{encrypt,decrypt}_block` 一一对应（want_sm4/decrypt）。\n'
    '  **无缺陷**。build/SP397-ONE-BLOCK-BOOL-SEMANTICS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP397 — one_block 布尔语义与公开 API 对应审查
**排查**：SP396 未验证项——`one_block` 布尔语义。
**结论**：4 处调用与 `aes/sm4_{encrypt,decrypt}_block` 一一对应
（want_sm4/decrypt）。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP397-ONE-BLOCK-BOOL-SEMANTICS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

