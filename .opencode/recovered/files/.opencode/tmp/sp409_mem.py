import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP409：`aead_secure_zero` 调用方覆盖完整性——914 处跨 78 文件\n'
    '  （密码学密集文件计数最高；AEAD 模式层全覆盖）。**无缺陷**。\n'
    '  build/SP409-SECURE-ZERO-CALLERS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP409 — aead_secure_zero 调用方覆盖完整性审查
**排查**：SP408 候选——`aead_secure_zero` 调用方覆盖。
**结论**：914 处跨 78 文件（密码学密集文件计数最高；AEAD 模式层全覆盖）。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP409-SECURE-ZERO-CALLERS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

