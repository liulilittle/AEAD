import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP384：`aead_secure_zero` 循环边界与 volatile 写入审查——\n'
    '  三路径（128/64 位批量 + 字节收尾）；630 组合 0 违规（写入恒等于 len、\n'
    '  全缓冲清零）；NULL 守卫；三类 volatile 写入；测试覆盖 core_secure_zero。\n'
    '  **无缺陷**。build/SP384-SECURE-ZERO-LOOP-BOUNDS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP384 — aead_secure_zero 循环边界与 volatile 写入审查
**排查**：SP383 同族——三路径循环边界 + volatile 语义。
**结论**：三路径（128/64 位批量 + 字节收尾）；630 组合 0 违规（写入恒等于
len、全缓冲清零）；NULL 守卫；三类 volatile 写入；测试覆盖 core_secure_zero。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP384-SECURE-ZERO-LOOP-BOUNDS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

