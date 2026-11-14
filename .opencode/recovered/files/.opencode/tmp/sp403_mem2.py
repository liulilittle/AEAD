import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-730 aead_backend_name 的枚举覆盖审查
[排查] SP402 候选——`aead_backend_name` 枚举-开关对应。
[结论] 无缺陷——13 cases 全覆盖（`AUTO=0..LOONGARCH=12`）；
      default→"unknown"（never NULL）。
[判据] 名称 helper 须全覆盖枚举且 default never NULL。
[实测] 13/13 对应。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP403 adds no new principle (backend_name covered by SP362).
print('memory.md unchanged (no new principle; backend_name covered by SP362)')

