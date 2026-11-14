import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-640 真非等价变异验证（& 1u → & 2u）
[症状] SP310 的 `>> 30` 变异连续 3 轮被修正为「等价变异」。本轮寻找真非等价变异。
[分析] `f(v) = ((v-1)>>31) & 1`，调用方 `1u - f(v)`。对 `v=0`（相等缓冲区）：
     `f=1` → `1-f=0`。变异 `& 2u` 给出 `f=0` → `1-0=1`（误判不等）。
[判据] ① 非等价变异须被测试拦截；② 判据：`v=0`（相等）须正确返回 0。
[实测] `& 2u` 变异 → ctest rc=8（KILLED）。
[结论] 测试套件对非等价变异敏感；SP310 的 `>> 30` 是等价变异。
[同族] D-638/D-639（等价性定性修正）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`& 1u` -> `& 2u` is a NON-equivalent mutation of '
    '`aead_ct_is_zero_u32`** (it flips the v=0 / equal-buffer case). The '
    'suite kills it (rc=8), confirming sensitivity to non-equivalent '
    'mutations (SP313, D-640).\n'
)
marker = '- **`stream_pad_ok` and `aead_ct_memcmp` share the same `diff` domain '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

