import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP338：将 3 个变异敏感门禁接入 `check-doc-gates.sh`（text-encoding/\n'
    '  floor-model/digest-ship）——17→21 门禁；3/3 变异 KILLED；21/21 PASS；\n'
    '  ctest rc=0。**已修复**。build/SP338-WIRE-INDEPENDENT-GATES.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP338 — 将 3 个变异敏感门禁接入 check-doc-gates.sh
**排查**：SP333 候选——3 个变异敏感门禁未接入门禁集。
**修复**：`check-doc-gates.sh` 的 `GATES` 数组新增 `check-text-encoding.py`、
`check-floor-model.py`、`digest-ship-check.sh`（17→21 门禁）。
**验证**：21/21 PASS；3/3 变异 KILLED（text-encoding 注入 U+FFFD、digest-ship
改函数名、floor-model 改 model）；恢复后 21/21 PASS；ctest rc=0。**已修复**。
报告 `build/SP338-WIRE-INDEPENDENT-GATES.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

