import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP290：`check-doc-macro-values.py` 的多行宏值截断缺陷——'
    '`header_defines()` 的 `[^\\n]+` **不合并续行** → `AEAD_VERSION_NUMBER`'
    '（值跨两行）只捕获 `\\` → 若文档内联该宏 → **误报不匹配**。'
    '**当前无害**（无文档内联），但**结构性缺陷**。**修法**：新增 '
    '`join_continuations(txt)`（`\\\\\\n[ \\t]*` → ` `），应用于头文件文本与'
    '文档块值。真树 `AEAD_VERSION_NUMBER` 现捕获完整值；门禁 PASS。'
    '**变异 2/2 KILLED**。build/SP290-MACRO-VALUES-MULTILINE-CONTINUATION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP290 — check-doc-macro-values.py 的多行宏值截断缺陷
**排查**：`check-doc-macro-usage.py` 的 `all_text()` 漏扫 `examples/`
（潜在缺陷，当前无害）；`check-doc-macro-values.py` 的 `header_defines()`
**不合并续行** → **真实缺陷**。
**缺陷**：`AEAD_VERSION_NUMBER` 值跨两行（`\\` 续行）→ 只捕获 `\\` →
若文档内联该宏 → 比较对象是 `\\` → **误报不匹配**。当前无害（无文档内联），
但**结构性缺陷**。
**修法**：新增 `join_continuations(txt)`（`\\\\\\n[ \\t]*` → ` `），应用于
头文件文本与文档块值。真树效果：`AEAD_VERSION_NUMBER` 现捕获完整值
`AEAD_VERSION_MAKE(...)`；门禁 PASS。
**自测三项**：真树 PASS（142 个）/ 多行值内联 PASS / 多行值错误 FAIL。
**变异 2/2 KILLED**：A（头文件值不合并）/ B（文档值不合并）。
**C0**：无 C 代码改动；`check-doc-macro-values.py` 真树 PASS；
17 个门禁全部 PASS。
报告 `build/SP290-MACRO-VALUES-MULTILINE-CONTINUATION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

