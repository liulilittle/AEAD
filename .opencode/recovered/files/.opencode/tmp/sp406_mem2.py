import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-733 aead_key_clear 调用方覆盖与清零完整性审查
[排查] SP405 候选——`aead_key_clear` 清零完整性与调用方。
[结论] 无缺陷——`secure_zero(sizeof(*key_ctx))` 清零 384 字节全结构体；
      生产 7 处；公开 API。
[判据] clear 须清零整个结构体（含对齐填充外的全部字段）。
[实测] sizeof(*key_ctx) == AEAD_KEY_BYTES == 384。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP406 adds no new principle (key_clear covered by SP382/SP383).
print('memory.md unchanged (no new principle; key_clear covered by SP382/SP383)')

