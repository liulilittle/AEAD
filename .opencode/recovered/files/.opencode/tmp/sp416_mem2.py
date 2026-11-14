import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-743 aead_cpu_supports 位映射完整性审查
[排查] SP415 候选——`cpu_supports` 的后端分支与位映射。
[结论] 无缺陷——12/12 非 AUTO 后端全覆盖；x86 依赖链单调
      （GFNI→AVX512→VAES→AVX2→AESNI）；MIPS64 由 `has_table` 判定。
[判据] 高级后端的 required 集须蕴含低级依赖；每后端须显式位判定。
[实测] 12/12 覆盖；依赖链蕴含成立。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP416 adds no new principle (cpu_supports covered by SP368).
print('memory.md unchanged (no new principle; cpu_supports covered by SP368)')

