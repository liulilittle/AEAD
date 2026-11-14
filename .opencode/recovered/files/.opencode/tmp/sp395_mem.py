import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP395：`aead_key_decrypt_block` 对称性审查——encrypt 仅 1 处调用\n'
    '  （`:164` 子密钥推导 `H=E(K,0)`）；decrypt 不存在（设计正确）。\n'
    '  **无缺陷**。build/SP395-KEY-DECRYPT-BLOCK-SYMMETRY.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP395 — aead_key_decrypt_block 对称性审查
**排查**：SP394 同族——`aead_key.c` block 加解密对称性。
**结论**：encrypt 仅 1 处调用（`:164` 子密钥推导 `H=E(K,0)`）；
decrypt 不存在（设计正确）。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP395-KEY-DECRYPT-BLOCK-SYMMETRY.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

