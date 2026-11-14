import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-727 aead_cipher_block_size 的 switch 覆盖审查
[排查] SP399 候选——枚举-开关对应。
[结论] 无缺陷——AES/SM4→16、CHACHA20→32、default（含 NONE）→0；
      枚举 6 值（NONE=0..COUNT=6）与契约一致。
[判据] NONE 走 default→0 须与头文件契约一致。
[实测] 枚举 6 值 vs switch 5 cases + default 一致。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP400 adds no new principle (cipher_block_size covered by SP361).
print('memory.md unchanged (no new principle; block_size covered by SP361)')

