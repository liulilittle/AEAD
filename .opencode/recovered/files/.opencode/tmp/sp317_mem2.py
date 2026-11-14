import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-644 性能基准验证（无缺陷）
[排查] `bench_*` 6 个 ctest；`check-floor-model.py`；`perf-floor-gate.sh`
     `--suites core --primitives ghash`。
[结论] 全部无缺陷——6/6 bench PASS；floor model ALL PASS；perf-floor-gate
     PASS（ratio=1.0064）。
[判据] 基准须通过且性能 floor 无回归。
[实测] 全部 PASS。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **The perf-floor gate is `scripts/perf-floor-gate.sh` with a '
    '`--build-dir`; `assert-floor-headroom.py` takes a REPORT.md and '
    'rejects stale reports (rc=77).** Run the gate, not the assert, when '
    'verifying current performance (SP317, D-644).\n'
)
marker = '- **`aead_tag_equal` is shared by 9 AEAD modes, not TLS-specific.** '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

