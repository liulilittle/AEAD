import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP381：`aead_key_encrypt_block` ops 调用与 `secure_zero` 覆盖审查——\n'
    '  SM4 3 参数 / AES 4 参数与 typedef 一致；soft 回退签名一致；\n'
    '  `secure_zero` 914 处调用覆盖 20+ 文件。**无缺陷**。\n'
    '  build/SP381-KEY-ENCRYPT-BLOCK-OPS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP381 — aead_key_encrypt_block ops 调用与 secure_zero 覆盖审查
**排查**：SP380 同族——ops 调用签名一致性 + secure_zero 覆盖。
**结论**：SM4 3 参数 / AES 4 参数与 typedef 一致；soft 回退签名一致；
secure_zero 914 处调用覆盖 20+ 文件。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP381-KEY-ENCRYPT-BLOCK-OPS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

