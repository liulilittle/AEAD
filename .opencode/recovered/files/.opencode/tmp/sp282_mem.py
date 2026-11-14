import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP282：`check-doc-field-comments.py` 的 `AEAD_ALIGN` 字段漏检——'
    '`FIELD` 正则要求字段**直接以类型开头**，但真树有 **19 个字段**是 '
    '`AEAD_ALIGN(...) uint8_t opaque[...]` 形式 → 注释检查与 `gaps` 报告'
    '**双双漏检**。**修法**：`FIELD` 正则新增可选前缀 '
    '`(?:AEAD_ALIGN\\([^)]*\\)\\s*)?`。真树 `fields: 208 → 227`、'
    '`documented structs: 36 → 55`。**变异 2/2 KILLED**。'
    'build/SP282-FIELD-COMMENTS-AEAD-ALIGN-MISSED.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP282 — check-doc-field-comments.py 的 AEAD_ALIGN 字段漏检
**盲区**：`FIELD` 正则 `^[ \\t]*(?P<type>...)` 要求字段**直接以类型开头**，
但真树有 **19 个字段**是 `AEAD_ALIGN(...) uint8_t opaque[...]` 形式
（对齐宏前缀）→ 注释检查与 `gaps` 报告**双双漏检**。
**修法**：`FIELD` 正则新增可选前缀 `(?:AEAD_ALIGN\\([^)]*\\)\\s*)?`。
真树效果：`fields: 208 → 227`（+19），`documented structs: 36 → 55`（+19）。
**自测四项**：真树 PASS / `AEAD_ALIGN` 字段带注释被识别 / 无注释被报告 /
detached 注释 FAIL。
**一处自测缺陷**：初版第 3 项断言 `1/1 commented; missing: opaque` 被
`tail -1` 截断 → 改为 `grep 'missing: opaque'`。
**变异 2/2 KILLED**：A（`AEAD_ALIGN` 前缀不识别）/ B（`gaps` 报告破坏）。
**C0**：无 C 代码改动；`check-doc-field-comments.py` 真树 PASS；
17 个门禁全部 PASS。
报告 `build/SP282-FIELD-COMMENTS-AEAD-ALIGN-MISSED.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

