import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP358：`aead_hdr_valid` 调用点审计——**53/53 全部检查返回值**（扫描器\n'
    '  4 处误报已人工确认）；kind 与变量类型 53/53 匹配。**无缺陷**。\n'
    '  build/SP358-HDR-VALID-CALL-SITES.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP358 — aead_hdr_valid 调用点审计
**排查**：SP357 未验证项——`aead_hdr_valid` 的所有调用点。
**结论**：53 处调用点全部检查返回值（`if (!...)` 模式；扫描器 4 处误报为
正则未匹配 `||`/多行，人工确认 `aead_policy.c:203`、`aead_chacha20.c:308,322`、
`aead_xts.c:473` 均在 `if` 条件中）；kind 与变量类型 53/53 匹配。**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP358-HDR-VALID-CALL-SITES.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

