import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP355：`aead_common.h` 公开 helper 调用点与契约扫描——20 个 `AEAD_API`\n'
    '  helper **全部有调用点**（最少 `aead_ctx_align` 4 处）；未知 kind→0。\n'
    '  **无缺陷**。build/SP355-COMMON-HELPERS-CALL-SITE-SCAN.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP355 — aead_common.h 公开 helper 调用点与契约扫描
**排查**：SP354 候选——扫描 `aead_common.h` 公开 helper。
**结论**：20 个 `AEAD_API` helper 全部有调用点（最少 `aead_ctx_align` 4 处）；
`aead_ctx_align`/`aead_ctx_bytes` 未知/FREE kind → 0（契约正确）；测试覆盖
完整。**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP355-COMMON-HELPERS-CALL-SITE-SCAN.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

