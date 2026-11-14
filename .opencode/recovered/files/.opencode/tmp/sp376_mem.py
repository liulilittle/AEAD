import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP376：`aead_key_init`/`aead_key_init_ex` 参数校验与失败清零审查——\n'
    '  6 项参数校验（NULL/cipher/key_len/backend）+ 先清零后校验；\n'
    '  7 返回点全部安全；临时缓冲区清零；init 委托 AUTO；\n'
    '  测试覆盖 `test_modes.c:104-205`。**无缺陷**。\n'
    '  build/SP376-KEY-INIT-VALIDATION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP376 — aead_key_init / aead_key_init_ex 参数校验与失败清零审查
**排查**：SP375 同族——`aead_key_init_ex` 参数校验 + 失败卫生。
**结论**：6 项参数校验（NULL/cipher/key_len/backend）+ 先清零后校验；
7 返回点全部安全；临时缓冲区清零；init 委托 AUTO；测试覆盖
`test_modes.c:104-205`。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP376-KEY-INIT-VALIDATION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

