import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP374：`aead_ctx_bytes`/`aead_ctx_align` 表索引边界审查——\n'
    '  19 项与 AEAD_CTX_KIND_COUNT 逐项对齐；18 BYTES 宏全 ≤ 65535（0 溢出）；\n'
    '  bytes 守卫 k>=COUNT→0；align 守卫 FREE/COUNT→0、否则 64；\n'
    '  测试覆盖 `test_core_utils.c:412-451`。**无缺陷**。\n'
    '  build/SP374-CTX-BYTES-ALIGN-BOUNDS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP374 — aead_ctx_bytes / aead_ctx_align 表索引边界审查
**排查**：SP373 同族——`aead_ctx_bytes`/`aead_ctx_align` 表边界。
**结论**：19 项与 AEAD_CTX_KIND_COUNT 逐项对齐；18 BYTES 宏全 ≤ 65535（0 溢出）；
bytes 守卫 k>=COUNT→0；align 守卫 FREE/COUNT→0、否则 64；测试覆盖
`test_core_utils.c:412-451`。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP374-CTX-BYTES-ALIGN-BOUNDS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

