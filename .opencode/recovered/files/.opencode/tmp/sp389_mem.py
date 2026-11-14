import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP389：`aead_partial_overlap` 边界正确性审查——NULL/零长→0；\n'
    '  `a==b`→0（合法原地）；`a<b`→`(b-a)<len`；`a>b`→`(a-b)<len2`；\n'
    '  64 组合穷举 0 不一致；6 处调用全传 len==len2。**无缺陷**。\n'
    '  build/SP389-PARTIAL-OVERLAP-BOUNDARY.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP389 — aead_partial_overlap 边界正确性审查
**排查**：SP388 同族候选——区间重叠判定。
**结论**：NULL/零长→0；`a==b`→0（合法原地）；`a<b`→`(b-a)<len`；
`a>b`→`(a-b)<len2`；64 组合穷举 0 不一致；6 处调用全传 len==len2。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP389-PARTIAL-OVERLAP-BOUNDARY.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

