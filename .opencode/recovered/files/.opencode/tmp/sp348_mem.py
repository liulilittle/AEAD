import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP348：`aead_pkcs7_unpad` 的 `len == 16`/`len > 16` 边界审查——\n'
    '  `stream_pad_ok` 用 `buf[len-i]`（相对末尾）；`len=16`/`32`/`17`\n'
    '  全部正确（接受/拒绝符合预期）。**无缺陷**。\n'
    '  build/SP348-PKCS7-UNPAD-BOUNDARIES.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP348 — aead_pkcs7_unpad 的 len == 16/len > 16 边界审查
**排查**：SP347 未验证项——`len == 16` 与 `len > 16` 边界。
**结论**：`stream_pad_ok` 用 `buf[len-i]`（相对末尾）；`len=16`（pad=1/2/8/16
接受，0/17/3 拒绝）、`len=32`（pad=4 接受，broken 拒绝）、`len=17`（pad=1
接受）全部正确。**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP348-PKCS7-UNPAD-BOUNDARIES.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

