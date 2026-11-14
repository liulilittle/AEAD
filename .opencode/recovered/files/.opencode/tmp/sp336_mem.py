import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP336：修复 `gen-kats.py` 的 NameError——`:27` 使用 `ROOT` 但 `:28-29`\n'
    '  才定义（脚本完全无法运行）；修复后 fail-closed（`FATAL: missing source\n'
    '  document`）。变异 KILLED；18 门禁 PASS。**已修复**。\n'
    '  build/SP336-FIX-GEN-KATS-NAMEERROR.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP336 — 修复 gen-kats.py 的 NameError
**排查**：SP335 候选——验证 `gen-kats.py` 的负控路径。
**缺陷**：`gen-kats.py:27` 使用 `ROOT` 但 `:28-29` 才定义 → **NameError，
脚本完全无法运行**。
**修复**：`HERE`/`ROOT` 定义移到 `DOCS` 之前。
**验证**：修复后 fail-closed（`FATAL: missing source document`）；变异 KILLED
（改回原顺序 → NameError 重现）；`py_compile` OK；18 门禁 PASS。**已修复**。
报告 `build/SP336-FIX-GEN-KATS-NAMEERROR.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

