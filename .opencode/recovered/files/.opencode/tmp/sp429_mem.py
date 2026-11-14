import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP429：`aead_neon_counted_ops` 与 `aead_neon_ops` 槽位对应——\n'
    '  22 vs 22，0 NULL 模式不匹配（剥离注释后）。**无缺陷**。\n'
    '  build/SP429-NEON-TABLES-SLOT-MATCH.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP429 — aead_neon_counted_ops 与 aead_neon_ops 槽位对应验证
**排查**：SP427 未验证项——两 NEON 表的槽位一一对应。
**结论**：22 vs 22，0 NULL 模式不匹配（剥离注释后）。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP429-NEON-TABLES-SLOT-MATCH.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

