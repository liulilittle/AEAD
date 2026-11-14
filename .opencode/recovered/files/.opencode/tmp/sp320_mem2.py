import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-647 跨架构 QEMU 矩阵验证
[排查] `qemu-matrix.sh --only smoke`（22 案例）与完整矩阵。
[结论] smoke 22/22 PASS；完整矩阵在 `test_aead_openssl_diff` 处
     SLOW(expected)（QEMU 下已知慢，非缺陷）。
[判据] 矩阵须覆盖 x86_64 与 aarch64 的 CPU 模型，且无意外 FAIL。
[实测] smoke 22/22 PASS；完整矩阵无意外 FAIL。
[同族] D-492（矩阵内偶发 FAIL，未闭环）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`qemu-matrix.sh --only smoke` is the fast baseline (22 cases).** '
    'The full matrix is slow because `test_aead_openssl_diff` times out '
    'under QEMU (SLOW(expected), not a defect) (SP320, D-647).\n'
)
marker = '- **`perf-floor-gate.sh --allow-known-gap` accepts the documented '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

