import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP385：`aead_wipe128_t` 定义与 `ct_memcmp`/`tag_equal` 常数时间性审查——\n'
    '  `__int128` 128 位批量类型；ct_memcmp 无条件 len 循环 + `|=` 累积 +\n'
    '  `1u - is_zero` 极性；7/7 向量正确；tag_equal 委托 ct_memcmp。\n'
    '  **无缺陷**。build/SP385-WIPE128-AND-CT-MEMCMP.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP385 — aead_wipe128_t 定义与 ct_memcmp/tag_equal 常数时间性审查
**排查**：SP384 同族——`aead_wipe128_t` + `ct_memcmp`/`tag_equal`。
**结论**：`__int128` 128 位批量类型；ct_memcmp 无条件 len 循环 + `|=` 累积 +
`1u - is_zero` 极性；7/7 向量正确；tag_equal 委托 ct_memcmp。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP385-WIPE128-AND-CT-MEMCMP.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

