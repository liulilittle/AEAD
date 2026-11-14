import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP340：修复 `build-all.sh` 的 `run_stage` rc 捕获缺陷——`if "$@"` 后\n'
    '  `$?` 恒为 0（失败阶段报告 rc=0 且 exit 0）；改为 `"$@"` 后立即 `rc=$?`。\n'
    '  A/B 验证 KILLED；18 处调用。**已修复**。\n'
    '  build/SP340-FIX-RUN-STAGE-RC-CAPTURE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP340 — 修复 build-all.sh 的 run_stage rc 捕获缺陷
**排查**：SP339 候选——审查 `build-all.sh` 的 `run_stage` 实现。
**缺陷**：`if "$@"; then ... fi` 后 `rc=$?` 捕获的是 **if 语句的状态（恒 0）**
而非命令状态 → 失败阶段报告 `rc=0` 且 `exit 0`（**失败构建看起来是绿的**）。
**修复**：`"$@"` 后立即 `rc=$?`，再判 `rc`。
**验证**：A/B 测试（buggy `FAILED (rc=0)` vs fixed `FAILED (rc=7)`）；
`bash -n` OK；`--help` rc=0；18 处 `run_stage` 调用。**已修复**。
报告 `build/SP340-FIX-RUN-STAGE-RC-CAPTURE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

