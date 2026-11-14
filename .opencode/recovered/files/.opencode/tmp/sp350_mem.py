import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP350：`aead_secure_zero` 实现与测试覆盖审查——`volatile` + 128/64 位\n'
    '  批量 + 字节收尾；测试覆盖全长度/对齐 + canary；`soft_core` PASS。\n'
    '  **无缺陷**。build/SP350-SECURE-ZERO-REVIEW.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP350 — aead_secure_zero 实现与测试覆盖审查
**排查**：SP349 候选——审查 `aead_secure_zero`（安全关键）。
**结论**：`volatile` + 128/64 位批量 + 字节收尾（字节粒度精确）；测试覆盖
全长度 0..80 × 全对齐 0..17 + canary；`ctest -R soft_core` PASS。**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP350-SECURE-ZERO-REVIEW.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

