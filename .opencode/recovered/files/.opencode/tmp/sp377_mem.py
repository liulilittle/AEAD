import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP377：`aead_key_dbl` GF(2^128) 乘法与调用顺序审查——\n'
    '  实现与 SP 8000-38B 一致（msb/mask/左移进位/条件 0x87）；\n'
    '  4/4 参考向量通过；调用顺序 L*=dbl(H)、L$=dbl(L*) 正确。\n'
    '  **无缺陷**。build/SP377-KEY-DBL-GF128.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP377 — aead_key_dbl GF(2^128) 乘法与调用顺序审查
**排查**：SP376 同族——`aead_key_dbl` 实现 + 调用顺序。
**结论**：实现与 SP 8000-38B 一致（msb/mask/左移进位/条件 0x87）；
4/4 参考向量通过；调用顺序 L*=dbl(H)、L$=dbl(L*) 正确。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP377-KEY-DBL-GF128.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

