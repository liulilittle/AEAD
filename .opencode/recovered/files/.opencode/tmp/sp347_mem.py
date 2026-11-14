import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP347：`aead_pkcs7_unpad` 的 `len < 16` 路径审查——零填充 + 整块检查\n'
    '  + `pad > len` 拒绝（无下溢）；padding oracle 分析**无泄露**。\n'
    '  **无缺陷**。build/SP347-PKCS7-UNPAD-SHORT-BUFFER.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP347 — aead_pkcs7_unpad 的 len < 16 路径审查
**排查**：SP346 候选——审查 `aead_pkcs7_unpad` 的入口边界。
**结论**：`len < 16` 路径零填充 + 整块检查 + `pad > len` 拒绝（无下溢）；
padding oracle 分析（`len=8,last=2/8` 拒绝；`len=1..15,last=1` 接受）
**无泄露**。**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP347-PKCS7-UNPAD-SHORT-BUFFER.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

