import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-717 aead_hdr_sane 调用方覆盖与五重检查审查
[排查] SP389 同族候选——`aead_hdr_sane`。
[结论] 无缺陷——五重检查 NULL/kind/magic/abi/`state<=FINAL(4)`；4 处调用
      （kind_of/state/key_sane）；枚举 0..4 全覆盖。
[判据] 上界检查须覆盖全部合法枚举值且拒绝损坏值。
[实测] 枚举 0..4 与 `state<=4` 一致。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP390 adds no new principle (hdr_sane already covered by SP373/SP357).
print('memory.md unchanged (no new principle; hdr_sane covered by SP373/SP357)')

