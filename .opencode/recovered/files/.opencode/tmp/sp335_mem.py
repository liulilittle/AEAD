import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP335：KAT 向量一致性验证与 camellia 文档补全——13 个 header COUNT\n'
    '  与文档记录**全部一致**（mismatches: 0）；`kat_camellia.h`（243 条）\n'
    '  **未记录**→补表项 + 合计 422 + 修正 gen-kats 声明。**已修复**。\n'
    '  build/SP335-KAT-CONSISTENCY-AND-CAMELLIA-DOC.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP335 — KAT 向量一致性验证与 camellia 文档补全
**排查**：SP334 候选——KAT 向量字节一致性。
**验证**：13 个 header 的 COUNT 宏与 `vectors_index.md` 记录**全部一致**
（编译期 `sizeof` 计算，mismatches: 0）；合计 179 一致。
**修复**：`kat_camellia.h`（243 条）未记录 → 补表项 + 合计 422 + 修正
`gen-kats.py` 声明（camellia 由独立生成器生成）。**已修复**。
**验证**：18 门禁 PASS；构建零错误零警告。
报告 `build/SP335-KAT-CONSISTENCY-AND-CAMELLIA-DOC.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

