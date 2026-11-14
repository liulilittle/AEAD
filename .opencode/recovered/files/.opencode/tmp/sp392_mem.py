import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP392：`aead_ctx_bytes`/`aead_ctx_align` 调用方覆盖——bytes 2 处\n'
    '  （含 `aead_version.c:69` 自检）；align 公开 API + 测试 3 处。\n'
    '  **无缺陷**。build/SP392-CTX-BYTES-ALIGN-CALLSITES.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP392 — aead_ctx_bytes / aead_ctx_align 调用方覆盖审查
**排查**：SP391 同族候选——两个 ctx 元数据 helper。
**结论**：bytes 2 处（含 `aead_version.c:69` 自检）；align 公开 API
（`include/aead/aead_common.h:450`）+ 测试 3 处。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP392-CTX-BYTES-ALIGN-CALLSITES.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

