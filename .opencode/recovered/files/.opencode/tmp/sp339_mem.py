import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP339：修复 `check-doc-gates.sh` 路径拼接脆弱性——`GATES` 改为仓库根\n'
    '  相对路径；循环直接执行 `"$g"`；21/21 PASS；CWD 无关（`/tmp` rc=0）。\n'
    '  **已修复**。build/SP339-FIX-GATE-PATH-HANDLING.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP339 — 修复 check-doc-gates.sh 路径拼接脆弱性
**排查**：SP338 候选——`check-doc-gates.sh:41,43` 的 `"scripts/$g"` 对
`../tests/oracle/check_kat_coverage.sh` 生成 `scripts/../tests/...`（脆弱）。
**修复**：`GATES` 改为仓库根相对路径；循环直接执行 `"$g"`。
**验证**：21/21 PASS；CWD 无关（`/tmp` 下 rc=0）；`build-all.sh:315` 调用正确。
**已修复**。
报告 `build/SP339-FIX-GATE-PATH-HANDLING.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

