import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-718 aead_status_str 未知值路径与 default 分支审查
[排查] SP390 同族候选——`aead_status_str` out-of-range。
[结论] 无缺陷——20 cases 与枚举 `OK=0`+`-1..-19` 一一对应；
      default→"unknown status"（never NULL）；无重复。
[判据] 枚举-开关须一一对应；default 须覆盖全部 out-of-range 且 never NULL。
[实测] 20 枚举 vs 20 cases 完全对应。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP391 adds no new principle (status_str covered by SP360).
print('memory.md unchanged (no new principle; status_str covered by SP360)')

