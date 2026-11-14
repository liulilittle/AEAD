import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP291：修 D-608——`check-doc-macro-usage.py` 的 `all_text()` 漏扫 '
    '`examples/`（`SOURCE_DIRS` 未含）→ 仅在 `examples/` 使用的公共宏会被'
    '误报"未使用"。**修法**：`SOURCE_DIRS` 加 `examples`。真树仍 PASS。'
    '**变异 1/1 KILLED**。build/SP291-MACRO-USAGE-EXAMPLES-SCAN.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP291 — check-doc-macro-usage.py 漏扫 examples/（D-608 修复）
**排查**：`check-doc-structs.py` 无缺陷（截断 0、同行内容 0、嵌套 0）；
`check-doc-macro-usage.py` 的 `all_text()` **漏扫 `examples/`** → **真实缺陷**。
**缺陷**：`SOURCE_DIRS = ['src', 'tests', 'bench']` 未含 `examples` →
仅在 `examples/` 使用的公共宏会被误报"未使用"。当前无害（`examples/`
引用 0 个公共宏），但**结构性缺陷**。
**修法**：`SOURCE_DIRS` 加 `examples`。真树仍 PASS（10 个未使用宏全白名单）。
**自测三项**：真树 PASS（10 个）/ 仅 `examples/` 使用的宏不被报告 /
无处使用的宏被报告。
**变异 1/1 KILLED**：A（`examples/` 不扫描）。
**C0**：无 C 代码改动；`check-doc-macro-usage.py` 真树 PASS；
17 个门禁全部 PASS。
报告 `build/SP291-MACRO-USAGE-EXAMPLES-SCAN.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

