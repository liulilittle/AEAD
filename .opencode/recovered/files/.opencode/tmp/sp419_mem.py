import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP419：`aead_cpu_features`/`use_counts`/`env_status`/`forced`\n'
    '  访问器契约——先 init 后原子加载；`use_counts` 纯表读取；\n'
    '  `FORCE_BAD`→AUTO。**无缺陷**。build/SP419-CPU-ACCESSOR-CONTRACTS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP419 — aead_cpu_features / aead_backend_use_counts 访问器契约审查
**排查**：SP418 候选——访问器契约。
**结论**：先 init 后原子加载；`use_counts` 纯表读取；`FORCE_BAD`→AUTO。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP419-CPU-ACCESSOR-CONTRACTS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

