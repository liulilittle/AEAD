import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP288：`check-doc-field-comments.py` 的 `AEAD_ALIGN` 跨行匹配缺陷——'
    '`FIELD` 的 `(?:AEAD_ALIGN\\([^)]*\\)\\s*)?` 中 `\\s*` 含 `\\n`，使 match '
    '**起始于 `AEAD_ALIGN` 行**而非字段行 → `field_comment_lines` 记录错误行号。'
    '**当前无害**（5 个 `AEAD_ALIGN` 字段均无注释），但**结构性缺陷**：'
    '未来加注释会误报 detached。**修法**：`\\s*` → `[ \\t]*`（不跨行）。'
    '真树 `fields: 227`、`detached: 0`、PASS。**变异 1/1 KILLED**。'
    'build/SP288-FIELD-COMMENTS-AEAD-ALIGN-LINE-NUMBER.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP288 — check-doc-field-comments.py 的 AEAD_ALIGN 跨行匹配缺陷
**排查**：① `STRUCT` 的 `[^}]*` 截断——真树 0 个；② `FIELD` 漏检同行多字段
——真树 0 个；③ **`AEAD_ALIGN` 前缀的 `\\s*` 跨行**——**真实缺陷**。
**缺陷**：`FIELD` 的 `(?:AEAD_ALIGN\\([^)]*\\)\\s*)?` 中 `\\s*` 含 `\\n`，
使 match **起始于 `AEAD_ALIGN` 行**而非字段行 → `field_comment_lines` 记录
错误行号。**当前无害**（5 个 `AEAD_ALIGN` 字段均无注释），但**结构性缺陷**：
未来给这些字段加注释会误报 detached。
**修法**：`\\s*` → `[ \\t]*`（不跨行）。真树效果：5 个字段的 match 起始于
**字段行**；`fields: 227`、`detached: 0`、PASS。
**自测四项**：真树 PASS（`fields: 227`）/ `AEAD_ALIGN` 字段带注释无 detached /
`AEAD_ALIGN` 字段无注释无 detached / detached 注释 FAIL。
**变异 1/1 KILLED**：A（`\\s*` 跨行）。
**C0**：无 C 代码改动；`check-doc-field-comments.py` 真树 PASS；
17 个门禁全部 PASS。
报告 `build/SP288-FIELD-COMMENTS-AEAD-ALIGN-LINE-NUMBER.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

