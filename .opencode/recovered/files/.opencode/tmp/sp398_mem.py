import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP398：`aead_ranges_overlap` 与 `aead_partial_overlap` 语义差异——\n'
    '  `a==b` 一处差异（ranges 计重叠/partial 计合法原地）；320 组合穷举\n'
    '  仅此差异；调用方用法一致。**无缺陷**。\n'
    '  build/SP398-RANGES-VS-PARTIAL-OVERLAP.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP398 — aead_ranges_overlap 与 aead_partial_overlap 语义差异审查
**排查**：SP397 未验证项——两个重叠判定 helper。
**结论**：`a==b` 一处差异（ranges 计重叠/partial 计合法原地）；
320 组合穷举仅此差异；调用方用法一致。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP398-RANGES-VS-PARTIAL-OVERLAP.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

