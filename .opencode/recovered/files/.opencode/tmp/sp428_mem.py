import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP428：`aead_soft_ops` 槽位覆盖——22 字段 vs 22 槽完全对齐；\n'
    '  11 非 NULL + 11 NULL（soft 不提供）；修正 SP394 的 24 误记。\n'
    '  **无缺陷**。build/SP428-SOFT-OPS-SLOT-COVERAGE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP428 — aead_soft_ops 槽位覆盖审查
**排查**：SP427 未验证项——`AEAD_SOFT_OPS_INIT` 的槽位覆盖。
**结论**：22 字段 vs 22 槽完全对齐；11 非 NULL + 11 NULL（soft 不提供）；
修正 SP394 的 24 误记。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP428-SOFT-OPS-SLOT-COVERAGE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

