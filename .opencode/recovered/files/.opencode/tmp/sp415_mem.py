import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP415：`aead_backend_best`/`pick_best` 选型顺序——12 项全覆盖\n'
    '  无遗漏/重复、SOFT 末位；CAS 单次写入 `g_cpu_best`。**无缺陷**。\n'
    '  build/SP415-BACKEND-BEST-PICK-ORDER.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP415 — aead_backend_best / pick_best 选型顺序审查
**排查**：SP414 候选——后端选型顺序。
**结论**：12 项全覆盖无遗漏/重复、SOFT 末位；CAS 单次写入 `g_cpu_best`。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP415-BACKEND-BEST-PICK-ORDER.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

