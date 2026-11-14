import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP406：`aead_key_clear` 调用方覆盖与清零完整性——\n'
    '  `secure_zero(sizeof(*key_ctx))` 清零 384 字节全结构体；生产 7 处；\n'
    '  公开 API。**无缺陷**。build/SP406-KEY-CLEAR-COVERAGE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP406 — aead_key_clear 调用方覆盖与清零完整性审查
**排查**：SP405 候选——`aead_key_clear` 清零完整性与调用方。
**结论**：`secure_zero(sizeof(*key_ctx))` 清零 384 字节全结构体；
生产 7 处；公开 API。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP406-KEY-CLEAR-COVERAGE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

