import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP311：修正 SP310 的定性——`>> 30` 对 `diff ∈ 0..0xFF` 与 `>> 31`\n'
    '  **完全等价**（0 个差异），非测试盲区。新增 `core_ct_memcmp_high_bits`\n'
    '  测试（遍历 32 位）。build/SP311-EQUIVALENCE-CORRECTION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP311 — 修正 SP310 的定性（真等价变异，非盲区）
**背景**：SP310 判定 `>> 31` → `>> 30` 为「测试盲区」。本轮验证其等价性。
**验证**：`aead_ct_memcmp` 的 `diff` 是**字节异或的或**（`diff |= pa[i]^pb[i]`），
故 `diff ∈ 0..0xFF`。对 `v ∈ 0..0xFF`，`>> 30` 与 `>> 31` **完全等价**
（0 个差异）→ **真等价变异**，非盲区。SP310 定性**错误**，已修正。
**新增测试**：`core_ct_memcmp_high_bits`（遍历 32 位，覆盖累加器高位）。
**结果**：`soft_core` PASS；全量 124/124 全过。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP311-EQUIVALENCE-CORRECTION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

