import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP438：`aead_key_*` 域剩余——init_ex 全路径清零（5 处）+\n'
    '  `aead_key_dbl` GF(2^128) 语义正确（5/5 向量）+ sane/clear/fail。\n'
    '  **无缺陷**。build/SP438-KEY-DOMAIN-REMAINING.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP438 — aead_key_* 域剩余函数审查
**排查**：SP437 候选——key 域剩余函数。
**结论**：init_ex 全路径清零（5 处）；aead_key_dbl GF(2^128) 语义正确
（5/5 向量）；sane/clear/fail/encrypt_block 契约完整。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP438-KEY-DOMAIN-REMAINING.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-765 aead_key_* 域剩余函数审查
[排查] SP437 候选——key 域剩余函数。
[结论] 无缺陷——init_ex 全路径清零（5 处）；aead_key_dbl GF(2^128) 语义正确
      （5/5 向量）；sane/clear/fail/encrypt_block 契约完整。
[判据] 失败路径须清零全部密钥材料；派生须与权威语义一致。
[实测] 5 处 secure_zero；dbl 5/5 向量 == 参考。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

