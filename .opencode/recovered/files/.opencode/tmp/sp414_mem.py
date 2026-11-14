import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP414：`aead_backend_available`/`compiled`/`has_table` 门控——\n'
    '  AUTO→0、SOFT→1、其他→cpu_supports；compiled 委托 has_table；\n'
    '  `TABLE_LEN==COUNT`。**无缺陷**。build/SP414-BACKEND-GATE-CHECKS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP414 — aead_backend_available / compiled / has_table 架构门控审查
**排查**：SP413 候选——后端可用性/编译/表存在性门控。
**结论**：AUTO→0、SOFT→1、其他→cpu_supports；compiled 委托 has_table；
`TABLE_LEN==COUNT`。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP414-BACKEND-GATE-CHECKS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

