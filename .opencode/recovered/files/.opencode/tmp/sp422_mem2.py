import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-749 aead_backend_selftest / selftest_all KAT 覆盖与架构守卫审查
[排查] SP421 候选——后端自测的覆盖与守卫。
[结论] 无缺陷——selftest 架构守卫 + default；selftest_all 遍历 12 后端全覆盖。
[判据] 每后端须有 KAT 或显式 NOT_SUPPORTED；架构外后端须有守卫。
[实测] 12/12 覆盖；0 遗漏/0 多余/0 重复。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP422 adds no new principle (selftest covered by SP366).
print('memory.md unchanged (no new principle; selftest covered by SP366)')

