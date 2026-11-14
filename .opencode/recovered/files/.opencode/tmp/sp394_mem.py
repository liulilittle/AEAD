import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP394：`aead_key_encrypt_block` ops 调用完整性——SM4/AES 双路径\n'
    '  + NULL 回退 soft + note_use；与 `aead_block_api.c:78-98` 模式一致；\n'
    '  `aead_backend_ops` 24 字段 APPEND-ONLY。**无缺陷**。\n'
    '  build/SP394-KEY-ENCRYPT-BLOCK-OPS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP394 — aead_key_encrypt_block 的 ops 调用完整性审查
**排查**：SP381/SP393 同族——ops 字段使用与回退。
**结论**：SM4/AES 双路径 + NULL 回退 soft + note_use；与
`aead_block_api.c:78-98` 模式一致；`aead_backend_ops` 24 字段 APPEND-ONLY。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP394-KEY-ENCRYPT-BLOCK-OPS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

