import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP418：`aead_backend_note_use` 调用点覆盖——75 处真实调用\n'
    '  跨 11 文件；SOFT:40/NEON:8/宏:9；6 类原语全覆盖。**无缺陷**。\n'
    '  build/SP418-NOTE-USE-CALLERS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP418 — aead_backend_note_use 调用点覆盖完整性审查
**排查**：SP417 候选——`note_use` 的调用点覆盖。
**结论**：75 处真实调用跨 11 文件；SOFT:40/NEON:8/宏:9；6 类原语全覆盖。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP418-NOTE-USE-CALLERS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

