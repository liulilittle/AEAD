import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-722 aead_key_decrypt_block 对称性审查
[排查] SP394 同族——`aead_key.c` block 加解密对称性。
[结论] 无缺陷——encrypt 仅 1 处调用（`:164` 子密钥推导 `H=E(K,0)`）；
      decrypt 不存在（设计正确）。
[判据] 子密钥推导只需 encrypt 方向；decrypt 缺失非缺陷。
[实测] grep 全库无 `aead_key_decrypt_block`。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP395 adds no new principle (key_encrypt_block call site covered by SP381).
print('memory.md unchanged (no new principle; key_encrypt_block covered by SP381)')

