import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP312：`stream_pad_ok` 的 `diff` 域分析——`diff |= (buf^pad) & in_pad`\n'
    '  仍为字节异或或（`0..0xFF`），与 `aead_ct_memcmp` 同域。\n'
    '  **修正 SP310 定性**（真等价变异，非盲区）。新增\n'
    '  `modes_pkcs7_unpad_all_pads_and_positions` 测试。\n'
    '  build/SP312-STREAM-PADOK-DOMAIN-ANALYSIS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP312 — stream_pad_ok 的 diff 域分析（修正 SP310 定性）
**背景**：SP310 判定 `>> 31` → `>> 30` 为「测试盲区」。SP311 验证
`aead_ct_memcmp` 的 `diff` 域为 `0..0xFF`。本轮验证 `stream_pad_ok`。
**分析**：`stream_pad_ok` 的 `diff |= (buf[len-i] ^ pad) & in_pad`——
`buf ^ pad` 是字节异或（≤ `0xFF`），`& in_pad` 保留位 → `diff` 仍是
按位或的字节值，故 `diff ∈ 0..0xFF`。**两处调用点同域**。
**结论**：`>> 30` 与 `>> 31` 对 `0..0xFF` **等价**。SP310 定性**错误**。
**新增测试**：`modes_pkcs7_unpad_all_pads_and_positions`（遍历所有合法 pad
与损坏位置）。
**结果**：`modes_pkcs7` PASS；全量 124/124 全过；`>> 30` 变异存活（等价）。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP312-STREAM-PADOK-DOMAIN-ANALYSIS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

