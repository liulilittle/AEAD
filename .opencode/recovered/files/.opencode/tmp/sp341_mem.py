import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP341：扫描 `if cmd; then ... fi; rc=$?` 同型缺陷——20 处 `rc=$?`\n'
    '  全部紧跟命令（**无同型缺陷**）。**无缺陷**。\n'
    '  build/SP341-SCAN-RC-CAPTURE-FAMILY.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP341 — 扫描 if cmd; then ... fi; rc=$? 同型缺陷
**排查**：SP340 候选——扫描其他脚本的同型 rc 捕获缺陷。
**结论**：20 处 `rc=$?` 全部紧跟命令（无 `if`/`fi`/`local` 间隔）→ 正确；
`perf-floor-gate.sh:776` 在 `if` 分支内捕获 `run_ctest_preserving` 状态（正确）。
**无同型缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP341-SCAN-RC-CAPTURE-FAMILY.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

