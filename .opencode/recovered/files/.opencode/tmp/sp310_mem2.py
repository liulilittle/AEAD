import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-637 等价变异测试发现测试盲区（>> 31 → >> 30）
[症状] `aead_ct_is_zero_u32` 的 `>> 31` → `>> 30`（非等价）变异**存活** →
     测试无法区分该行为变化。
[根因] `diff` 是字节异或的按位或累积值，`>> 30` 仅在 `diff = 2^30` 时与
     `>> 31` 不同（`v = 2^30 + 1`）；测试未覆盖该边界。
[判据] ① 非等价变异须被测试拦截；② 判据：`diff = 2^30` 须有测试。
[实测] 变异存活（测试盲区）。
[同族] D-636（变异测试须验证 ctest 层的红）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **Equivalent-mutant testing exposes test blind spots.** `>> 31` -> '
    '`>> 30` in `aead_ct_is_zero_u32` survived because no test drives `diff` '
    'to `2^30`. Add boundary tests for bit 30 (SP310, D-637).\n'
)
marker = '- **A mutation must be verified at the TEST layer, not just the build.** '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

