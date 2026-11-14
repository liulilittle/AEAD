import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP425：`aead_name_eq` 实现——大小写不敏感逐字符 + 长度相等；\n'
    '  14/14 向量正确；前缀安全。**无缺陷**。\n'
    '  build/SP425-NAME-EQ-SEMANTICS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP425 — aead_name_eq 实现审查
**排查**：SP424 未验证项——`aead_name_eq` 的大小写不敏感语义。
**结论**：大小写不敏感逐字符 + 长度相等；14/14 向量正确；前缀安全。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP425-NAME-EQ-SEMANTICS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

