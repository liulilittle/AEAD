import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-724 one_block 布尔语义与公开 API 对应审查
[排查] SP396 未验证项——`one_block` 布尔语义。
[结论] 无缺陷——4 处调用与 `aes/sm4_{encrypt,decrypt}_block` 一一对应
      （want_sm4/decrypt）。
[判据] 布尔参数须与公开 API 名一一对应，无歧义组合。
[实测] 4 组合 (0,0)/(0,1)/(1,0)/(1,1) 全覆盖。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP397 adds no new principle (one_block covered by SP394/SP396).
print('memory.md unchanged (no new principle; one_block covered by SP394)')

