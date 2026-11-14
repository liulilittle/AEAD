import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP393：`aead_wipe128_t` 定义与用法——`__SIZEOF_INT128__==16` 时\n'
    '  `__int128` 16 字节批量；`#else` 用 `uint64_t` 8 字节；头尾字节循环；\n'
    '  非公开 API。**无缺陷**。build/SP393-WIPE128-T-DEFINITION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP393 — aead_wipe128_t 定义与用法确认
**排查**：SP385/SP392 未验证项——`aead_wipe128_t`。
**结论**：`__SIZEOF_INT128__==16` 时 `__int128` 16 字节批量；`#else` 用
`uint64_t` 8 字节；头尾字节循环；非公开 API。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP393-WIPE128-T-DEFINITION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

