import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-645 扩展 perf-floor-gate 验证（sm4-ctr + aes-ctr）
[排查] `perf-floor-gate.sh --primitives sm4-ctr,aes-ctr`。
[结论] 全部无缺陷——sm4-ctr ratio=1.0029 PASS；aes-128-ctr ratio=0.9097 PASS；
     correctness 10/10；negative 3/3；performance 2/2。
[判据] 每个原语的性能 floor 须无回归。
[实测] 全部 PASS。
[同族] D-644（ghash perf-floor 验证）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`perf-floor-gate.sh` accepts multiple `--primitives` '
    '(e.g. `sm4-ctr,aes-ctr`).** Each primitive is checked against its '
    'floor; all must pass (SP318, D-645).\n'
)
marker = '- **The perf-floor gate is `scripts/perf-floor-gate.sh` with a '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

