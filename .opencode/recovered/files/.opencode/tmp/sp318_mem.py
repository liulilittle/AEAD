import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP318：扩展 perf-floor-gate 验证——`sm4-ctr` ratio=1.0029 PASS、\n'
    '  `aes-128-ctr` ratio=0.9097 PASS（2/2 performance，10/10 correctness，\n'
    '  3/3 negative）。**无缺陷**。build/SP318-PERF-FLOOR-EXTENDED.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP318 — 扩展 perf-floor-gate 验证（sm4-ctr + aes-ctr）
**排查**：SP317 候选——其他原语 perf-floor。
**验证**：`perf-floor-gate.sh --primitives sm4-ctr,aes-ctr`：
- `sm4-ctr` ratio=1.0029 PASS；
- `aes-128-ctr` ratio=0.9097 PASS；
- correctness 10/10，negative 3/3，performance 2/2。
**结论**：**无缺陷**。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP318-PERF-FLOOR-EXTENDED.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

