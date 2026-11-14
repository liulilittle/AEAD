import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP314：极性反转变异验证——`1u - f(v)` → `f(v)`（反转 `aead_ct_memcmp`\n'
    '  返回值）→ ctest 层 **KILLED**（rc=8）。`core_ct_memcmp_polarity` 拦截。\n'
    '  build/SP314-POLARITY-REVERSAL-MUTATION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP314 — 极性反转变异验证（1u - f(v) → f(v)）
**背景**：SP313 验证 `& 2u` 非等价变异被 KILLED。本轮验证极性反转。
**变异**：`return (int)(1u - aead_ct_is_zero_u32(diff));` →
`return (int)(aead_ct_is_zero_u32(diff));`（反转返回值：相等报 1，不等报 0）。
**结果**：ctest 层 **KILLED**（rc=8）；`core_ct_memcmp_polarity` 拦截。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP314-POLARITY-REVERSAL-MUTATION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

