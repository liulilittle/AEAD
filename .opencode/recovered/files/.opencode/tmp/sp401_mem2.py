import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-728 aead_backend_is_poison 调用方覆盖审查
[排查] SP400 候选——poison 检查调用方。
[结论] 无缺陷——`0xFF` 哨兵比较；12 处调用覆盖
      block/chacha20/poly1305/xts/ccp/mac 路径。
[判据] poison 检查须覆盖全部 dispatch 路径，否则测试钩子可被绕过。
[实测] 12 处调用跨 6 个模块。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP401 adds no new principle (poison hook covered by SP369).
print('memory.md unchanged (no new principle; poison hook covered by SP369)')

