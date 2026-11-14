import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP357：`aead_hdr_sane` magic/kind 绑定验证 + SP356 结论纠正——\n'
    '  magic=BASE^kind（自洽校验用头中 kind，类型校验用调用方 kind）；\n'
    '  **纠正 SP356 错误**（`aead_ctx_state` 实为 6 处测试，非死代码）。\n'
    '  **无缺陷**。build/SP357-HDR-SANE-AND-SP356-CORRECTION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP357 — aead_hdr_sane magic/kind 绑定验证 + SP356 结论纠正
**排查**：SP356 收尾矛盾——`aead_ctx_state` 是否死代码。
**纠正**：SP356 原结论**错误**（`aead_ctx_state` 6 处测试 + `aead_ctx_kind_of`
6 处测试 + `aead.hpp` 7 处调用）；根因是 grep 命令拼写失误。
**SP357 验证**：magic=BASE^kind（`aead_internal.h:96-97`）；`aead_hdr_sane`
用**头中 kind** 自洽校验（`aead_core.c:396`）；`aead_hdr_valid` 用**调用方
kind** 类型校验（`aead_internal.h:118`）；四重检查（kind/magic/abi/state）。
**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP357-HDR-SANE-AND-SP356-CORRECTION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

