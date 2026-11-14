import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP361：身份 helper 枚举覆盖审查（cipher/mode/backend）——\n'
    '  `aead_cipher_name` 6/6、`aead_mode_name` 16/16、`aead_backend_name` 13/13\n'
    '  完整覆盖（无遗漏/多余/重复 + default）；`block_size`/`key_size`/`key_len_ok`\n'
    '  域行为正确；测试覆盖全枚举 + 未知值 + 边界。**无缺陷**。\n'
    '  build/SP361-IDENTITY-HELPERS-ENUM-COVERAGE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP361 — 身份 helper 枚举覆盖审查（cipher/mode/backend）
**排查**：SP360 同族——审查 `aead_cipher_name`/`aead_mode_name`/`aead_backend_name`
三张 switch 表与枚举的一致性，及 `block_size`/`key_size`/`key_len_ok` 域行为。
**结论**：三张表完整覆盖（6/6、16/16、13/13，无遗漏/多余/重复 + default）；
域行为正确（AES 接受 16/24/32、SM4/ChaCha20 仅本长度、未知→0）；
测试覆盖全枚举 + 未知值 + 边界。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP361-IDENTITY-HELPERS-ENUM-COVERAGE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

