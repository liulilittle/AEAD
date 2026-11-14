import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP317：性能基准验证——6/6 `bench_*` PASS；`check-floor-model.py`\n'
    '  ALL PASS；`perf-floor-gate.sh` ghash ratio=1.0064 PASS。\n'
    '  **无缺陷**。build/SP317-PERF-BENCHMARK-VERIFICATION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP317 — 性能基准验证
**排查**：SP316 候选——性能基准验证（`bench_*` 6 个测试）。
**验证**：
- `bench_*` ctest：6/6 PASS（16.27 s）；
- `check-floor-model.py`：ALL PASS（每个 floor 与 model 一致）；
- `perf-floor-gate.sh --suites core --primitives ghash`：**PASS**
  （ratio=1.0064；correctness 10/10，negative 3/3，performance 1/1）。
**结论**：**无缺陷**。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP317-PERF-BENCHMARK-VERIFICATION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

