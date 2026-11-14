import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP408：`aead_key_init_ex` 与 `aead_key_init` 差异及 backend 校验——\n'
    '  `_ex` 先清零再校验 NULL/cipher 域/key_len/backend_resolve；\n'
    '  `init` 委托 `_ex(AUTO)`。**无缺陷**。\n'
    '  build/SP408-KEY-INIT-EX-BACKEND-CHECK.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP408 — aead_key_init_ex 与 aead_key_init 差异及 backend 校验审查
**排查**：SP407 候选——两个 init 的差异与 backend 校验。
**结论**：`_ex` 先清零再校验 NULL/cipher 域/key_len/backend_resolve；
`init` 委托 `_ex(AUTO)`。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP408-KEY-INIT-EX-BACKEND-CHECK.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

