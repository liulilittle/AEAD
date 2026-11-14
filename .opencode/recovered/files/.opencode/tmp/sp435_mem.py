import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP435：`aead_cpu_pick_best` 选择逻辑——12 项优先级链 + 双重守卫；\n'
    '  与枚举 14 项对齐（0 缺失 0 多余）；CAS + 无锁等待。**无缺陷**。\n'
    '  build/SP435-CPU-PICK-BEST.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP435 — aead_cpu_pick_best 选择逻辑审查
**排查**：SP434 候选——CPU 后端选择逻辑。
**结论**：12 项优先级链 + 双重守卫；与枚举 14 项对齐（0 缺失 0 多余）；
CAS + 无锁等待。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP435-CPU-PICK-BEST.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-762 aead_cpu_pick_best 选择逻辑审查
[排查] SP434 候选——CPU 后端选择逻辑。
[结论] 无缺陷——12 项优先级链 + 双重守卫；与枚举 14 项对齐（0 缺失 0 多余）；
      CAS + 无锁等待。
[判据] 优先级链须覆盖全部非 AUTO 后端；守卫须同时校验能力与表。
[实测] pick_best 12 项 == 枚举非 AUTO/COUNT 12 项。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

