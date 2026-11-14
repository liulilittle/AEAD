import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP349：`aead_tag_equal` 调用方极性审查——9 处调用全部 `!= 0` 拒绝\n'
    '  （契约 0=相等）；参数对称无关。**无缺陷**。\n'
    '  build/SP349-TAG-EQUAL-POLARITY-AUDIT.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP349 — aead_tag_equal 调用方极性审查
**排查**：SP348 候选——审查 `aead_tag_equal` 所有调用方的极性约定。
**结论**：9 处调用全部 `!= 0` 拒绝（契约 0=相等，1=不同）；参数对称无关。
**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP349-TAG-EQUAL-POLARITY-AUDIT.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

