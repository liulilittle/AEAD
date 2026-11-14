import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-729 aead_cipher_name / aead_mode_name 未知值路径审查
[排查] SP401 候选——两个名称 helper 的枚举-开关对应与 default。
[结论] 无缺陷——cipher 6 cases 全覆盖、mode 16 cases 全覆盖；
      default→"unknown"（never NULL）。
[判据] 名称 helper 须全覆盖枚举且 default never NULL。
[实测] cipher 6/6、mode 16/16 对应。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP402 adds no new principle (name helpers covered by SP361).
print('memory.md unchanged (no new principle; name helpers covered by SP361)')

