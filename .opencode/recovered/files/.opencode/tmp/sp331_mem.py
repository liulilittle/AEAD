import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP331：修复 `check_kat_coverage.sh` 孤儿门禁——阶段 1 重写（区分\n'
    '  verify_kats 目标与独立测试覆盖）；接入 `check-doc-gates.sh`（18 门禁）。\n'
    '  变异测试 KILLED（rc=1→0）；ctest rc=0。**已修复**。\n'
    '  build/SP331-FIX-ORPHANED-KAT-GATE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP331 — 修复 check_kat_coverage.sh 孤儿门禁
**排查**：SP330 候选——修复 `check_kat_coverage.sh` 孤儿门禁。
**修复**：阶段 1 重写（每个 `kat_*.h` 须被 `verify_kats.c` 遍历**或**被
`tests/**/*.c` 遍历；排除 `.opencode`/`build*` 副本）；接入
`scripts/check-doc-gates.sh`（18 门禁）。
**验证**：变异测试 KILLED（删除 `test_camellia.c` KAT 循环 → rc=1 FAIL；
恢复 → rc=0 OK）；18 门禁全部 PASS；ctest rc=0。**已修复**。
**C0**：构建零错误零警告。
报告 `build/SP331-FIX-ORPHANED-KAT-GATE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

