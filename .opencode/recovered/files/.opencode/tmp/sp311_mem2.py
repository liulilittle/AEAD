import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-638 SP310 定性错误（>> 30 实为等价变异）
[症状] SP310 判定 `aead_ct_is_zero_u32` 的 `>> 31` → `>> 30` 为「测试盲区」。
[根因] 未分析 `diff` 的实际输入域——`diff` 是字节异或的或（0..0xFF），
     对该域 `>> 30` 与 `>> 31` 完全等价（0 个差异）。
[判据] ① 等价性须按**实际输入域**判定，非全定义域；
     ② 判据：对 `v ∈ 0..0xFF` 验证 `>> 30 == >> 31`。
[实测] 0 个差异 → 真等价变异，非盲区。
[纠正] SP310 定性已修正；新增 `core_ct_memcmp_high_bits` 测试。
[同族] D-637（等价变异测试发现盲区——定性错误）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **Judge equivalence on the ACTUAL input domain, not the full type '
    'range.** `aead_ct_is_zero_u32` receives `diff` in 0..0xFF (byte-XOR '
    'OR), where `>> 30` and `>> 31` are equivalent. SP310 called it a blind '
    'spot; it was not (SP311, D-638).\n'
)
marker = '- **Equivalent-mutant testing exposes test blind spots.** '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

