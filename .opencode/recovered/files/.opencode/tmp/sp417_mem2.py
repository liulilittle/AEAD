import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-744 aead_cpu_detect 架构分派完整性审查
[排查] SP416 候选——`aead_cpu_detect` 的架构分派。
[结论] 无缺陷——8 分支 + `#else` 兜底；8 定义 9 调用（arm 复用）、0 缺失。
[判据] 每个架构分支须有对应 detect 定义；未知架构须兜底 0。
[实测] 8/8 定义对应；#else *features=0。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP417 adds no new principle (cpu_detect covered by SP368).
print('memory.md unchanged (no new principle; cpu_detect covered by SP368)')

