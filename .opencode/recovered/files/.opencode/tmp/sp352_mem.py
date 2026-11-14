import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP352：`aead_ct_memcmp` 的 NULL 处理与长度边界审查——`len==0` 先于\n'
    '  NULL 检查（不解引用）；`len` 公开 → 分支顺序无泄露；`soft_core` PASS。\n'
    '  **无缺陷**。build/SP352-CT-MEMCMP-NULL-AND-LEN.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP352 — aead_ct_memcmp 的 NULL 处理与长度边界审查
**排查**：SP349 未验证项——`aead_ct_memcmp` 的 NULL 处理与长度边界。
**结论**：`len==0` 先于 NULL 检查（不解引用）；`len` 是公开参数（tag 长度）
→ 分支顺序无泄露；测试覆盖极性/NULL/长度；`soft_core` PASS。**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP352-CT-MEMCMP-NULL-AND-LEN.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

