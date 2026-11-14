import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-753 aead_ops_for 分派逻辑审查
[排查] SP425 候选——`aead_ops_for` 的分派与 NULL 回退。
[结论] 无缺陷——越界/NULL→soft_ops；指针数组 14 槽（AUTO+13 后端）；
      38 处调用；never NULL 契约符合。
[判据] ops 分派须 never NULL；未编译后端须回退 soft 而非 NULL。
[实测] 38 处调用；AUTO/SOFT 槽恒非 NULL。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP426 adds no new principle (ops_for covered by SP364/SP365).
print('memory.md unchanged (no new principle; ops_for covered by SP364/SP365)')

