import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP430：`aead_soft_selftest` KAT 覆盖——AES-128（FIPS-197）+\n'
    '  SHA-256（abc）；双向验证 + 全路径清零；Python 计算验证通过。\n'
    '  **无缺陷**。build/SP430-SOFT-SELFTEST-KAT.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP430 — aead_soft_selftest 的 KAT 覆盖审查
**排查**：SP429 候选——soft 后端的 KAT 覆盖。
**结论**：AES-128（FIPS-197）+ SHA-256（abc）；双向验证 + 全路径清零；
Python 计算验证通过。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP430-SOFT-SELFTEST-KAT.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

