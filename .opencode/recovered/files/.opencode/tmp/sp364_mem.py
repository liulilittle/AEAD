import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP364：backend 表索引对齐与 GHASH 槽位审查——`g_backend_tables`\n'
    '  x86-64 分支 13 项与枚举逐项对齐；x86 5 表 GHASH 全非 NULL\n'
    '  （pclmul/vpclmul）；`provides_ghash` 边界正确；测试覆盖。**无缺陷**。\n'
    '  build/SP364-BACKEND-TABLE-GHASH-SLOTS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP364 — backend 表索引对齐与 GHASH 槽位审查
**排查**：SP363 同族——`g_backend_tables` 索引对齐 + 各 ops 表 GHASH 槽位。
**结论**：x86-64 分支 13 项与枚举逐项对齐；x86 5 表 GHASH 全非 NULL
（aesni/avx2/vaes→pclmul，avx512/gfni→vpclmul）；`provides_ghash` 边界正确
（AUTO/SOFT→0、无表→0、s390x 特殊）；测试覆盖完整。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP364-BACKEND-TABLE-GHASH-SLOTS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

