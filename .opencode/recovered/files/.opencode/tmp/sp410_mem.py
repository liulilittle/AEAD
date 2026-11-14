import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP410：`aead_key_fail` 错误路径清零——`key_ctx` 全清零（含\n'
    '  schedule）；`h` 为派生常量非原始密钥；失败路径不可达（poison\n'
    '  提前拦截）。**无缺陷**。build/SP410-KEY-FAIL-PATH.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP410 — aead_key_fail 错误路径清零完整性审查
**排查**：SP409 候选——`aead_key_init_ex` 失败路径清零。
**结论**：`key_ctx` 全清零（含 schedule）；`h` 为派生常量非原始密钥；
失败路径不可达（poison 提前拦截）。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP410-KEY-FAIL-PATH.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

