import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP370：`aead_backend_note_use` 调用点覆盖审查——78 处调用点；\n'
    '  SCOPE 宣称的 6 类原语（block/ChaCha20/Poly1305/CMAC/GHASH/POLYVAL/XTS）\n'
    '  全部插桩；加速路径记 latch、soft 回退记 SOFT，与计数语义一致。\n'
    '  **无缺陷**。build/SP370-NOTE-USE-COVERAGE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP370 — aead_backend_note_use 调用点覆盖审查
**排查**：SP369 同族——验证 SCOPE 宣称的 Phase 5 原语插桩覆盖。
**结论**：78 处调用点；SCOPE 宣称的 6 类原语全部插桩；加速路径记 latch、
soft 回退记 SOFT，与计数语义一致。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP370-NOTE-USE-COVERAGE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

