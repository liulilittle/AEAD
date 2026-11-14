import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-723 block_decrypt 调用方覆盖与模式层 decrypt ops 使用审查
[排查] SP395 未验证项——`block_decrypt` 与 decrypt ops。
[结论] 无缺陷——3 处调用（单块/in-place/distinct 批量）；
      `aes_decrypt_block` 14 处、`sm4_decrypt_block` 12 处、
      `*_decrypt_blocks` 各 3 处。
[判据] 批量 decrypt 的 in-place 路径须经本地 tmp + secure_zero。
[实测] 3 处调用全部覆盖。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP396 adds no new principle (block_decrypt call sites covered by SP394/SP381).
print('memory.md unchanged (no new principle; block_decrypt covered by SP394)')

