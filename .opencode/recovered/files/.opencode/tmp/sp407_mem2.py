import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-734 aead_cipher_key_len_ok 的 switch 覆盖审查
[排查] SP406 候选——枚举-开关对应。
[结论] 无缺陷——AES {16,24,32}、SM4/CHACHA20 各自常量、default→0；
      5 个有效 cipher 全覆盖。
[判据] 有效 cipher 须全覆盖；NONE/out-of-range 走 default→0。
[实测] 5/5 有效 cipher 对应。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP407 adds no new principle (key_len_ok covered by SP361).
print('memory.md unchanged (no new principle; key_len_ok covered by SP361)')

