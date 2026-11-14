import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP297：`check-doc-macro-usage.py` 漏扫 `include/aead/`——'
    '`all_text()` 扫 `src/tests/bench/examples/docs/scripts`，**不扫 '
    '`include/aead/`** → 一个**仅在另一个公共头文件中使用**的宏会被误报'
    '"未使用"。**当前无害**（真树 0 个此类宏），但**结构性缺陷**。'
    '**修法**：扫描根增加 `include/aead`。真树仍 PASS。**变异 1/1 KILLED**。'
    'build/SP297-MACRO-USAGE-INCLUDE-SCAN.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP297 — check-doc-macro-usage.py 漏扫 include/aead/
**排查**：`check-doc-api-comments.py` 的 `decl_lines` 与条件编译交互
（SP284 已修，无新缺陷）；`check-doc-macro-usage.py` 的 `all_text()`
**不扫 `include/aead/`** → **真实缺陷**（潜在）。
**缺陷**：一个**仅在另一个公共头文件中使用**的宏会被误报"未使用"。
当前无害（真树 0 个此类宏），但**结构性缺陷**。
**修法**：`all_text()` 的扫描根增加 `include/aead`（各宏自身头文件仍由
调用方按 basename 跳过）。真树仍 PASS（10 个未使用宏全白名单）。
**自测三项**：真树 PASS（10 个）/ 仅在另一公共头文件使用的宏不被报告 /
无处使用的宏被报告。
**变异 1/1 KILLED**：A（不扫 `include/aead/`）。
**C0**：无 C 代码改动；`check-doc-macro-usage.py` 真树 PASS；
17 个门禁全部 PASS。
报告 `build/SP297-MACRO-USAGE-INCLUDE-SCAN.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

