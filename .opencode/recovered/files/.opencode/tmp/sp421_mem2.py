import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-748 aead_cpu_has 的 mask 语义审查
[排查] SP420 候选——`aead_cpu_has` 的位掩码语义。
[结论] 无缺陷——`mask==0`→1；否则全包含；20+ 处调用（位或组合）。
[判据] 多特性门控须用全包含语义；空集须恒真。
[实测] 20+ 处调用全部位或组合。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP421 adds no new principle (cpu_has covered by SP363).
print('memory.md unchanged (no new principle; cpu_has covered by SP363)')

