import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-739 aead_key_encrypt_block 的 soft 回退 note_use 计数语义审查
[排查] SP411 候选——soft 回退的 `note_use` 计数语义。
[结论] 无缺陷——2 处 `note_use(SOFT)`（index 1）；表钳制 + 原子递增；
      符合 SCOPE 契约。
[判据] 显式回退须记入 SOFT 槽；表外 id 须钳制到 AUTO。
[实测] 2 处 note_use(SOFT)；钳制逻辑覆盖。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP412 adds no new principle (note_use covered by SP369/SP370).
print('memory.md unchanged (no new principle; note_use covered by SP369/SP370)')

