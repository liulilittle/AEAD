import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP315：`aead_tag_equal` 包装层极性反转验证——`return aead_ct_memcmp(...)`\n'
    '  → `return 1 - aead_ct_memcmp(...)`（伪造接受）→ ctest 层 **KILLED**\n'
    '  （rc=8）。build/SP315-TAG-EQUAL-POLARITY-MUTATION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP315 — aead_tag_equal 包装层极性反转验证
**背景**：SP314 验证 `aead_ct_memcmp` 极性反转被 KILLED。本轮验证其包装层
`aead_tag_equal`。
**变异**：`return aead_ct_memcmp(a, b, len);` →
`return 1 - aead_ct_memcmp(a, b, len);`（相等报 1，伪造接受）。
**结果**：ctest 层 **KILLED**（rc=8）；AEAD open() 测试拦截。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP315-TAG-EQUAL-POLARITY-MUTATION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

