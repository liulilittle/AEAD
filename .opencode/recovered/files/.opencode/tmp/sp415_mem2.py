import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-742 aead_backend_best / pick_best 选型顺序审查
[排查] SP414 候选——后端选型顺序。
[结论] 无缺陷——12 项全覆盖无遗漏/重复、SOFT 末位；CAS 单次写入
      `g_cpu_best`。
[判据] 选型表须全覆盖非 AUTO 后端；SOFT 须为末位兜底。
[实测] 12/12 对应，0 遗漏/0 多余/0 重复。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP415 adds no new principle (pick_best covered by SP363).
print('memory.md unchanged (no new principle; pick_best covered by SP363)')

