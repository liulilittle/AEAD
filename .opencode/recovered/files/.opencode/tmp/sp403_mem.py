import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP403：`aead_backend_name` 枚举覆盖——13 cases 全覆盖\n'
    '  （`AUTO=0..LOONGARCH=12`）；default→"unknown"（never NULL）。\n'
    '  **无缺陷**。build/SP403-BACKEND-NAME-SWITCH.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP403 — aead_backend_name 的枚举覆盖审查
**排查**：SP402 候选——`aead_backend_name` 枚举-开关对应。
**结论**：13 cases 全覆盖（`AUTO=0..LOONGARCH=12`）；default→"unknown"
（never NULL）。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP403-BACKEND-NAME-SWITCH.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

