import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-664 core_ct_memcmp_high_bits 覆盖审查
[排查] SP311 新增的 `core_ct_memcmp_high_bits` 覆盖（32 位 + 多字节累积）。
[结论] 无缺陷——32 位遍历 + 全 0xFF + 相等；`diff` 域上界 0xFF
      （`aead_core.c:172` 字节 OR），`>>31`/`>>30` 完全等价。
[判据] 常量时间比较测试须覆盖 diff 域全部可达值。
[实测] diff ∈ 0..0xFF 全覆盖；无多字节累积盲区。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`aead_ct_memcmp`\'s `diff` is a byte-wise OR of XORs, so its domain '
    'is exactly 0..0xFF — `>>31` and `>>30` are indistinguishable there.** '
    'When auditing a constant-time comparison, bound the accumulator\'s '
    'reachable domain before claiming a shift-amount blind spot; a domain '
    'bounded to one byte makes the shift width unobservable (SP337, D-664).\n'
)
marker = '- **`gen-kats.py:27` used `ROOT` before its definition '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

