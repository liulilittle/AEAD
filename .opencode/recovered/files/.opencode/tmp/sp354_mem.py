import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP354：`aead_memxor` 调用点契约扫描——`src/` 无调用（公开 API）；\n'
    '  契约「不得重叠」已文档化（`docs/api/aead_common.en.md:364`）。\n'
    '  **无缺陷**。build/SP354-MEMXOR-CALL-SITE-SCAN.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP354 — aead_memxor 调用点契约扫描
**排查**：SP353 未验证项——扫描 `aead_memxor` 调用点。
**结论**：`src/` 无调用（公开 API，`AEAD_API` + 文档化）；契约「不得重叠」
已文档化（`docs/api/aead_common.en.md:364`）。**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP354-MEMXOR-CALL-SITE-SCAN.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

