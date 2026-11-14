import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP342：扫描管道后 `$?`/`PIPESTATUS` 缺陷——3 处管道后 `$?` 捕获\n'
    '  **全部正确使用 `PIPESTATUS[0]`**（perf-floor-gate ×2、qemu-cross-suite）。\n'
    '  **无缺陷**。build/SP342-SCAN-PIPESTATUS-FAMILY.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP342 — 扫描管道后 $?/PIPESTATUS 缺陷
**排查**：SP341 候选——扫描管道后 `$?` 捕获（`| tee`/`| grep` 后 `$?` 是
最后一个命令的状态）。
**结论**：3 处命中全部正确使用 `PIPESTATUS[0]`（`perf-floor-gate.sh:584-585`、
`:728-729`、`qemu-cross-suite.sh:231-232`）；`qemu-cross-suite.sh:235` 的
`else` 分支无管道 → `RC=$?`（正确）。**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP342-SCAN-PIPESTATUS-FAMILY.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

