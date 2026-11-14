import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-646 剩余原语 perf-floor 验证
[排查] `perf-floor-gate.sh --primitives poly1305,sha-512,sha3-256,sha3-512,
     blake2b --allow-known-gap`。
[结论] 全部无缺陷——poly1305 0.8379；sha-512 1.1382；sha3-256 0.9391；
     sha3-512 0.9133；blake2b 1.0313（5/5 PASS）。
[判据] 全部 8 个原语的性能 floor 须无回归。
[实测] 全部 PASS。
[同族] D-645（sm4-ctr + aes-ctr）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`perf-floor-gate.sh --allow-known-gap` accepts the documented '
    'SHA-512 gap** (ratio ~1.14). All 8 primitives pass their floors '
    '(SP319, D-646).\n'
)
marker = '- **`perf-floor-gate.sh` accepts multiple `--primitives` '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

