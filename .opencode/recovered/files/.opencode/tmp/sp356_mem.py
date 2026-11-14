import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP356：`aead_ctx_kind_of`/`aead_ctx_state` 非法输入与测试覆盖审查——\n'
    '  `aead_hdr_sane` 四重检查（magic+ABI+kind+state），非法→FREE；\n'
    '  `aead_ctx_state` **无调用方**（死代码）；`aead_ctx_kind_of` 有调用方但\n'
    '  无直接测试。**无代码缺陷**。build/SP356-CTX-KIND-OF-STATE-REVIEW.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP356 — aead_ctx_kind_of/aead_ctx_state 非法输入与测试覆盖审查
**排查**：SP355 未验证项——审查 `aead_ctx_kind_of`/`aead_ctx_state` 的非法输入处理。
**结论**：`aead_hdr_sane` 四重检查（magic+ABI+kind+state），非法→FREE；
`aead_ctx_state` **无调用方**（死代码）；`aead_ctx_kind_of` 有调用方（`aead.hpp` 7 处+
`aead_key_sane`）但**无直接测试**。「无代码缺陷」；`aead_ctx_state` 死代码
须用户决策。**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP356-CTX-KIND-OF-STATE-REVIEW.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

