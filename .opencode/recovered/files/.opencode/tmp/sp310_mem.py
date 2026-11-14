import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP310：等价变异测试——`>> 31` → `>> 30`（非等价）**存活** →\n'
    '  测试**无法区分**该行为变化（`diff = 2^30` 边界未覆盖）。\n'
    '  **测试盲区**（非代码缺陷）。build/SP310-EQUIVALENT-MUTATION-BLIND-SPOT.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP310 — 等价变异测试（>> 31 → >> 30）发现测试盲区
**背景**：SP309 候选——等价变异测试。
**测试设计**：A（`& 1u` → `& 3u`，等价，预期存活）；B（`>> 31` → `>> 30`，
非等价，预期 KILLED）。
**结果**：A 存活（等价，符合预期）；**B 存活（测试盲区）**；还原后 124/124。
**分析**：`aead_ct_is_zero_u32(diff)` 的 `diff` 是字节异或的按位或累积值，
`>> 30` 仅在 `diff = 2^30` 时与 `>> 31` 不同（`v = 2^30 + 1`）。测试未覆盖
该边界（第 30 位需特定字节模式）。**测试盲区**（非代码缺陷）。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP310-EQUIVALENT-MUTATION-BLIND-SPOT.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

