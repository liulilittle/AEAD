import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP337：`core_ct_memcmp_high_bits` 覆盖审查——32 位遍历 + 全 0xFF +\n'
    '  相等；`diff` 域上界 0xFF（字节 OR）→ `>>31`/`>>30` 完全等价。\n'
    '  **无缺陷**。build/SP337-CORE-CT-MEMCMP-HIGH-BITS-COVERAGE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP337 — core_ct_memcmp_high_bits 覆盖审查
**排查**：SP336 候选——审查 SP311 新增的 `core_ct_memcmp_high_bits` 覆盖。
**结论**：`test_core_utils.c:218-246` 遍历 32 位 + 全 0xFF + 相等；`diff` 域
上界 0xFF（`aead_core.c:172` 字节 OR）→ `>>31`/`>>30` 完全等价。**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP337-CORE-CT-MEMCMP-HIGH-BITS-COVERAGE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

