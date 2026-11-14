import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP404：`aead_poison_check` 调用方覆盖——`src/` 0 处、`tests/` 0 处；\n'
    '  `AEAD_INLINE` internal，**死代码**（同族 SP345）。\n'
    '  build/SP404-POISON-CHECK-CALLSITES.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP404 — aead_poison_check 调用方覆盖审查
**排查**：SP403 候选——`aead_poison_check` 使用状态。
**结论**：`src/` 0 处、`tests/` 0 处；`AEAD_INLINE` internal，**死代码**
（同族 SP345）。**待决**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP404-POISON-CHECK-CALLSITES.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

