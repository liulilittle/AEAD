import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP360：`aead_status_str` switch 覆盖完整性审查——**20/20 完整覆盖**\n'
    '  （无遗漏/多余/重复 + default）；测试覆盖全枚举 + 未知值 + 不含数字。\n'
    '  **无缺陷**。build/SP360-STATUS-STR-SWITCH-COVERAGE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP360 — aead_status_str switch 覆盖完整性审查
**排查**：SP359 同族——审查 `aead_status_str` 的 switch 覆盖。
**结论**：枚举 20 个状态码，switch **20/20 完整覆盖**（无遗漏/多余/重复 + default）；
测试覆盖全枚举遍历、未知值（-1000/12345 → "unknown status"）、不含数字/负号。
**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP360-STATUS-STR-SWITCH-COVERAGE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

