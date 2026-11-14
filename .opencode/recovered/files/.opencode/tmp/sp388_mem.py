import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP388：`aead_pkcs7_unpad` 的 `len==0`/`len<16` 路径审查——\n'
    '  `len==0`→AUTH_FAILED（不解引用）；`len<16`→零填充块 +\n'
    '  `pad>len` 拒绝 + secure_zero；9/9 向量正确；常数时间性保持。\n'
    '  **无缺陷**。build/SP388-PKCS7-UNPAD-SHORT-PATHS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP388 — aead_pkcs7_unpad 的 len==0 / len<16 路径审查
**排查**：SP387 同族候选——`aead_pkcs7_unpad` 短缓冲区路径。
**结论**：`len==0`→AUTH_FAILED（不解引用）；`len<16`→零填充块 +
`pad>len` 拒绝 + secure_zero；9/9 向量正确；常数时间性保持。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP388-PKCS7-UNPAD-SHORT-PATHS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

