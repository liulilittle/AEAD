import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP375：`aead_key_sane`/访问器与 `aead_key_encrypt_block` 边界审查——\n'
    '  三重 sane 检查；访问器安全默认（NONE/AUTO/0）；clear NULL 安全 + 清零；\n'
    '  encrypt_block SM4/AES 双路径 NULL 检查 + soft 回退 + note_use；\n'
    '  测试覆盖 `test_core_utils.c:404-532`。**无缺陷**。\n'
    '  build/SP375-KEY-SANE-AND-ACCESSORS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP375 — aead_key_sane / 访问器与 aead_key_encrypt_block 边界审查
**排查**：SP374 同族——`aead_key_sane`/访问器/`aead_key_encrypt_block`。
**结论**：三重 sane 检查；访问器安全默认（NONE/AUTO/0）；clear NULL 安全 +
清零；encrypt_block SM4/AES 双路径 NULL 检查 + soft 回退 + note_use；
测试覆盖 `test_core_utils.c:404-532`。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP375-KEY-SANE-AND-ACCESSORS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

