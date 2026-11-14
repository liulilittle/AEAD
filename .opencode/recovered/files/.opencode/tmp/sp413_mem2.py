import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-740 aead_backend_resolve 的 env 交互完整性审查
[排查] SP412 候选——`resolve` 与 env 的优先级链。
[结论] 无缺陷——优先级链 poison→env→requested→forced→best→soft；
      14/14 向量正确。
[判据] 显式 requested 不得与 forced 冲突；env 错误须显式失败。
[实测] 14/14 向量正确。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP413 adds no new principle (backend_resolve covered by SP365/SP371).
print('memory.md unchanged (no new principle; resolve covered by SP365/SP371)')

