import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-677 aead_secure_zero 实现与测试覆盖审查
[排查] SP349 候选——`aead_secure_zero`（安全关键）。
[结论] 无缺陷——`volatile` + 128/64 位批量 + 字节收尾；测试覆盖全长度/对齐
      + canary；`soft_core` PASS。
[判据] 安全擦除须防优化消除（volatile）且字节粒度精确（不多不少）。
[实测] 实现与测试均正确。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`aead_secure_zero` uses a `volatile` pointer with 128/64-bit bulk '
    'stores and a byte-granularity head/tail, and its test sweeps every '
    'length 0..80 at every alignment 0..17 with a canary tail.** A secure '
    'wipe must be both optimisation-proof (volatile) and exact (touch exactly '
    'len bytes) — a bulk store that overshoots corrupts neighbours, and an '
    'undershoot leaves key material (SP350, D-677).\n'
)
marker = '- **All nine `aead_tag_equal` call sites reject on `!= 0`, matching the '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

