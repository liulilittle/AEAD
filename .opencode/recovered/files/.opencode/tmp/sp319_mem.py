import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP319：剩余原语 perf-floor 验证——`poly1305` ratio=0.8379、\n'
    '  `sha-512` 1.1382、`sha3-256` 0.9391、`sha3-512` 0.9133、\n'
    '  `blake2b` 1.0313（5/5 PASS，含已知 gap）。**无缺陷**。\n'
    '  build/SP319-PERF-FLOOR-REMAINING.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP319 — 剩余原语 perf-floor 验证
**排查**：SP318 候选——其他原语 perf-floor（poly1305/sha-512/sha3-256/
sha3-512/blake2b）。
**验证**：`perf-floor-gate.sh --primitives poly1305,sha-512,sha3-256,sha3-512,
blake2b --allow-known-gap`：
- `poly1305` ratio=0.8379 PASS；`sha-512` 1.1382 PASS；`sha3-256` 0.9391 PASS；
- `sha3-512` 0.9133 PASS；`blake2b` 1.0313 PASS；
- correctness 10/10，negative 3/3，performance 5/5。
**结论**：**无缺陷**。全部 8 个原语（ghash/sm4-ctr/aes-ctr/poly1305/
sha-512/sha3-256/sha3-512/blake2b）perf-floor 均无回归。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP319-PERF-FLOOR-REMAINING.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

