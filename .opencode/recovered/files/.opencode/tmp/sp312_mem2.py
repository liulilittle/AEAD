import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-639 stream_pad_ok 的 diff 域与 aead_ct_memcmp 相同
[症状] SP310 判定 `>> 31` → `>> 30` 为「测试盲区」；SP312 验证
     `stream_pad_ok` 的 `diff` 仍为字节异或或（`0..0xFF`），两处调用点同域。
[根因] `diff |= (buf^pad) & in_pad`——XOR 值 ≤ 0xFF，`& in_pad` 保留位，
     不产生 >0xFF 的值。
[判据] ① 等价性须按**实际输入域**判定；② 两处调用点须分别验证。
[实测] `diff ∈ 0..0xFF`，`>> 30` 与 `>> 31` 等价。
[纠正] SP310 定性错误，已在 D-638/D-639 修正。
[同族] D-638（SP310 定性错误）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`stream_pad_ok` and `aead_ct_memcmp` share the same `diff` domain '
    '(0..0xFF).** Both OR per-byte XORs, so `>> 30` and `>> 31` are '
    'equivalent on the actual input range. Do not report a blind spot '
    'without checking the domain (SP312, D-639).\n'
)
marker = '- **Judge equivalence on the ACTUAL input domain, not the full type '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

