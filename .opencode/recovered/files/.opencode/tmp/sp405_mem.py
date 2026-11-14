import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP405：`aead_key_sane` 调用方覆盖——3 处公开访问器（cipher/\n'
    '  backend/rounds），失败返回 NONE/AUTO/0 安全默认。**无缺陷**。\n'
    '  build/SP405-KEY-SANE-CALLSITES.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP405 — aead_key_sane 调用方覆盖审查
**排查**：SP404 候选——`aead_key_sane` 调用方与安全默认。
**结论**：3 处公开访问器（cipher/backend/rounds），失败返回 NONE/AUTO/0
安全默认。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP405-KEY-SANE-CALLSITES.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

