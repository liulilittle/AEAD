import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP417：`aead_cpu_detect` 架构分派——8 分支 + `#else` 兜底；\n'
    '  8 定义 9 调用（arm 复用）、0 缺失。**无缺陷**。\n'
    '  build/SP417-CPU-DETECT-ARCH-DISPATCH.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP417 — aead_cpu_detect 架构分派完整性审查
**排查**：SP416 候选——`aead_cpu_detect` 的架构分派。
**结论**：8 分支 + `#else` 兜底；8 定义 9 调用（arm 复用）、0 缺失。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP417-CPU-DETECT-ARCH-DISPATCH.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

