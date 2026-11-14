import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP420：`aead_backend_announce` 副作用与 `cpu_init` CAS 并发——\n'
    '  announce 仅 REPORT（发布构建 no-op）；CAS 单次初始化 + 有界\n'
    '  yield 等待。**无缺陷**。build/SP420-ANNOUNCE-AND-INIT-CAS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP420 — aead_backend_announce 副作用与 aead_cpu_init CAS 并发审查
**排查**：SP419 候选——announce 副作用与 init 并发。
**结论**：announce 仅 REPORT（发布构建 no-op）；CAS 单次初始化 +
有界 yield 等待。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP420-ANNOUNCE-AND-INIT-CAS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

