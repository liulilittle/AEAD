import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-741 aead_backend_available / compiled / has_table 架构门控审查
[排查] SP413 候选——后端可用性/编译/表存在性门控。
[结论] 无缺陷——AUTO→0、SOFT→1、其他→cpu_supports；compiled 委托
      has_table；`TABLE_LEN==COUNT`。
[判据] 表长须等于枚举数；表外 id 须拒绝。
[实测] TABLE_LEN = ((size_t)AEAD_BACKEND_COUNT)。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP414 adds no new principle (backend gating covered by SP363/SP364).
print('memory.md unchanged (no new principle; backend gating covered by SP363/SP364)')

