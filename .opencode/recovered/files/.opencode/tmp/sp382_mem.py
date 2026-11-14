import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP382：密钥材料路径 `secure_zero` 覆盖审查——\n'
    '  `key_fail`/`key_init_ex` 清零；35 个 clear 函数含 secure_zero；\n'
    '  `aead_key_decrypt_block` 不存在（只需 encrypt 方向，非缺陷）。\n'
    '  **无缺陷**。build/SP382-SECURE-ZERO-KEY-PATHS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP382 — 密钥材料路径 secure_zero 覆盖审查
**排查**：SP381 未验证项——`aead_key.c` 与 clear 函数的 secure_zero 覆盖。
**结论**：`key_fail`/`key_init_ex` 清零；35 个 clear 函数含 secure_zero；
`aead_key_decrypt_block` 不存在（只需 encrypt 方向，非缺陷）。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP382-SECURE-ZERO-KEY-PATHS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

