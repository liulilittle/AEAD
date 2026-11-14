import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP378：`expand_key_auto` 回退逻辑与契约审查——AES 5 后端 switch\n'
    '  + GFNI 门控 + portable 回退；SM4 ZKSED 门控 + portable 回退；\n'
    '  SM4 字节一致契约（差分测试固定）；加速 schedule 定义存在。\n'
    '  **无缺陷**。build/SP378-EXPAND-KEY-AUTO-FALLBACK.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP378 — expand_key_auto 回退逻辑与契约审查
**排查**：SP377 同族——`aead_key_expand.c` AES/SM4 分派与回退。
**结论**：AES 5 后端 switch + GFNI 门控 + portable 回退；SM4 ZKSED 门控 +
portable 回退；SM4 字节一致契约（差分测试固定）；加速 schedule 定义存在。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP378-EXPAND-KEY-AUTO-FALLBACK.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

