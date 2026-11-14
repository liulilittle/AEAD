import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP439：`aead_cipher_*` 域——3 函数 5 cipher 全覆盖（0 缺失）；\n'
    '  常量 16/64/16/32 一致；AES key_len_ok 接受三种长度。**无缺陷**。\n'
    '  build/SP439-CIPHER-DOMAIN.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP439 — aead_cipher_* 域审查
**排查**：SP438 候选——cipher 域函数。
**结论**：3 函数 5 cipher 全覆盖（0 缺失）；常量 16/64/16/32 一致；
AES key_len_ok 接受三种长度。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP439-CIPHER-DOMAIN.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-766 aead_cipher_* 域审查
[排查] SP438 候选——cipher 域函数。
[结论] 无缺陷——3 函数 5 cipher 全覆盖（0 缺失）；常量 16/64/16/32 一致。
[判据] switch 须覆盖全部枚举；常量须与算法规格一致。
[实测] 5/5 cipher 覆盖；BLOCK_BYTES=16/CHACHA20=64/SM4=16/CHACHA20_KEY=32。
[注意] AES key_len_ok 接受 16/24/32 全部三种（设计意图，非缺陷）。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

