import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP431：`aead_x86_selftest` KAT 覆盖——AES 三档+CTR+GHASH+SM4；\n'
    '  三重守卫 + 全路径清零；Python 独立验证（FIPS-197/GB/T 32907）。\n'
    '  **无缺陷**。build/SP431-X86-SELFTEST-KAT.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP431 — aead_x86_selftest 的 KAT 覆盖审查
**排查**：SP430 候选——x86 后端的 KAT 覆盖。
**结论**：AES 三档+CTR+GHASH+SM4；三重守卫 + 全路径清零；
Python 独立验证（FIPS-197/GB/T 32907）。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP431-X86-SELFTEST-KAT.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

