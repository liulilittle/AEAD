import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP334：修复 `vectors_index.md` 的 `/tmp` 路径违规——正文与代码块改为\n'
    '  `$ROOT/.opencode/tmp/aead-docs/`（仓库内临时目录）；18 门禁 PASS。\n'
    '  **已修复**。build/SP334-FIX-VECTOR-INDEX-TMP-PATH.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP334 — 修复 vectors_index.md 的 /tmp 路径违规
**排查**：SP333 候选——KAT 生成器审查。
**修复**：`tests/vectors/vectors_index.md:30-41` 正文与代码块改为
`$ROOT/.opencode/tmp/aead-docs/`（仓库内临时目录，禁止系统 TEMP）。
**验证**：`grep` 确认无 `/tmp/aead-docs` 残留；18 门禁 PASS；
`check-doc-commands.py` rc=0；构建零错误零警告。**已修复**。
报告 `build/SP334-FIX-VECTOR-INDEX-TMP-PATH.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

