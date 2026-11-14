import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
old = (
    '- SP356：`aead_ctx_kind_of`/`aead_ctx_state` 非法输入与测试覆盖审查——\n'
    '  `aead_hdr_sane` 四重检查（magic+ABI+kind+state），非法→FREE；\n'
    '  `aead_ctx_state` **无调用方**（死代码）；`aead_ctx_kind_of` 有调用方但\n'
    '  无直接测试。**无代码缺陷**。build/SP356-CTX-KIND-OF-STATE-REVIEW.md。\n'
)
new = (
    '- SP356（已纠正）：`aead_ctx_kind_of`/`aead_ctx_state` 非法输入与测试覆盖\n'
    '  审查——`aead_hdr_sane` 四重检查（magic+ABI+kind+state），非法→FREE；\n'
    '  两者**均有测试**（`test_core_utils.c:402-409,458-467,487-488`、\n'
    '  `test_modes.c:1610`）与调用方（`aead.hpp` 7 处 + `aead_key_sane`）。\n'
    '  **无缺陷**。build/SP356-CTX-KIND-OF-STATE-REVIEW.md。\n'
)
assert old in s, 'SP356 plan entry not found'
s = s.replace(old, new, 1)
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md corrected')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
old2 = (
    '## SP356 — aead_ctx_kind_of/aead_ctx_state 非法输入与测试覆盖审查\n'
    '**排查**：SP355 未验证项——审查 `aead_ctx_kind_of`/`aead_ctx_state` 的非法输入处理。\n'
    '**结论**：`aead_hdr_sane` 四重检查（magic+ABI+kind+state），非法→FREE；\n'
    '`aead_ctx_state` **无调用方**（死代码）；`aead_ctx_kind_of` 有调用方（`aead.hpp` 7 处+\n'
    '`aead_key_sane`）但**无直接测试**。「无代码缺陷」；`aead_ctx_state` 死代码\n'
    '须用户决策。**无缺陷**。\n'
)
new2 = (
    '## SP356（已纠正）— aead_ctx_kind_of/aead_ctx_state 非法输入与测试覆盖审查\n'
    '**排查**：SP355 未验证项——审查 `aead_ctx_kind_of`/`aead_ctx_state` 的非法输入处理。\n'
    '**结论**：`aead_hdr_sane` 四重检查（magic+ABI+kind+state），非法→FREE；\n'
    '两者**均有测试**（`test_core_utils.c:402-409,458-467,487-488`、`test_modes.c:1610`）\n'
    '与调用方（`aead.hpp` 7 处 + `aead_key_sane`）。**无缺陷**。\n'
    '**纠正**：原结论（`aead_ctx_state` 死代码）**错误**——由 grep 命令拼写\n'
    '失误导致漏报；已复核确认 6 处测试调用。\n'
)
assert old2 in s2, 'SP356 process entry not found'
s2 = s2.replace(old2, new2, 1)
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md corrected')

