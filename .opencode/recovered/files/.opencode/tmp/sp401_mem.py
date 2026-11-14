import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP401：`aead_backend_is_poison` 调用方覆盖——`0xFF` 哨兵比较；\n'
    '  12 处调用覆盖 block/chacha20/poly1305/xts/ccp/mac 路径。\n'
    '  **无缺陷**。build/SP401-BACKEND-IS-POISON-CALLSITES.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP401 — aead_backend_is_poison 调用方覆盖审查
**排查**：SP400 候选——poison 检查调用方。
**结论**：`0xFF` 哨兵比较；12 处调用覆盖 block/chacha20/poly1305/xts/ccp/mac
路径。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP401-BACKEND-IS-POISON-CALLSITES.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

