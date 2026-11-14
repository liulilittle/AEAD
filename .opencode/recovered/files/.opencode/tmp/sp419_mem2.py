import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-746 aead_cpu_features / aead_backend_use_counts 访问器契约审查
[排查] SP418 候选——访问器契约。
[结论] 无缺陷——先 init 后原子加载；`use_counts` 纯表读取；
      `FORCE_BAD`→AUTO。
[判据] 访问器须先确保 init 再读共享状态；哨兵值须归一。
[实测] 4 个访问器全部 init-then-load。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP419 adds no new principle (accessors covered by SP367).
print('memory.md unchanged (no new principle; accessors covered by SP367)')

