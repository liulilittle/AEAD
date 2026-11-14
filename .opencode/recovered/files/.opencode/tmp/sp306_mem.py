import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP306：门禁扫描范围与 `ROOT` 常量一致性排查——`blocks()` 未闭合围栏\n'
    '  行为（纯提取器，无缺陷）；18 个脚本 `ROOT` 全为 `/mnt/f/AEAD`；\n'
    '  `check-doc-api-comments.py`/`check-doc-field-comments.py` 的\n'
    '  `DOCS = docs/api`（正确）；`check-doc-enum-comments.py` 只扫 `HDR`；\n'
    '  `check-internal-comments.py`/`check-macro-shifts.py` 扫描范围正确。\n'
    '  **本轮无缺陷**。build/SP306-SCAN-SCOPE-AUDIT-NO-DEFECT.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP306 — 门禁扫描范围与 ROOT 常量一致性排查（无缺陷）
**排查**：SP305 候选——① `blocks()` 未闭合围栏行为；② `ROOT` 常量一致性；
③ `check-doc-api-comments.py`/`check-doc-field-comments.py` 扫描范围；
④ `check-doc-enum-comments.py` 扫描范围；⑤ `check-internal-comments.py`/
`check-macro-shifts.py` 扫描范围。
**结论**：全部**无缺陷**——`blocks()` 是纯提取器（无报错能力，未闭合围栏
延伸 EOF 不静默通过门禁）；18 个脚本 `ROOT` 全为 `/mnt/f/AEAD`；各门禁扫描
范围正确（`docs/api`、`HDR`、`SRC`）。
**C0**：无代码改动；17 个门禁全部 PASS。
报告 `build/SP306-SCAN-SCOPE-AUDIT-NO-DEFECT.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

