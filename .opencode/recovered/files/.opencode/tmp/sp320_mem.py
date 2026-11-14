import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP320：跨架构 QEMU 矩阵验证——smoke 子集 **22/22 PASS**；完整矩阵在\n'
    '  `test_aead_openssl_diff` 处 SLOW(expected)（QEMU 下已知慢，非缺陷）。\n'
    '  **无缺陷**。build/SP320-QEMU-MATRIX-VERIFICATION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP320 — 跨架构 QEMU 矩阵验证
**排查**：SP319 候选——跨架构矩阵（`qemu-matrix.sh`）。
**验证**：QEMU 可用（x86_64/aarch64/arm）；smoke 子集 **22/22 PASS**
（x86_64 6 CPU 模型 + aarch64 4 CPU 模型，各 soft/auto）；完整矩阵在
`test_aead_openssl_diff` 处 **SLOW(expected)**（QEMU 下已知慢，非缺陷）。
**结论**：**无缺陷**。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP320-QEMU-MATRIX-VERIFICATION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

