import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP277：`check-doc-macro-values.py` 幽灵宏盲区——文档内联头文件'
    '**不存在的宏名**（幽灵宏）→ `if name not in hdr: continue` **静默跳过**'
    '（与 D-571/D-573/D-577 同族）。**修法**：`name not in hdr` 时 FAIL '
    '并打印 `<not defined in any public header>`，同时计入 `checked`'
    '（否则 `failures > checked`）。**一处自测缺陷（关键）**：初版断言 '
    'FAIL + 宏名 + `<not defined`，**未断言计数** → 变异 B（幽灵宏不计入 '
    '`checked`）SURVIVED；收紧为 `1 of 1 inlined macro` 后 **2/2 KILLED**。'
    'build/SP277-DOC-MACRO-VALUES-GHOST-MACRO.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP277 — check-doc-macro-values.py 的幽灵宏盲区
**盲区**：文档内联头文件**不存在的宏名**（幽灵宏）→ `if name not in hdr:
continue` **静默跳过**（与 D-571/D-573/D-577 同族）。
探针：`AEAD_GHOST`（头文件无）→ 静默跳过；`AEAD_FOO 8`（头文件 7）→ FAIL；
`C` 大写 fence 与 `~~~` fence 均正确识别。旧输出 `3 of 4`——幽灵宏未计入。
**修法**：`name not in hdr` 时 **FAIL** 并打印 `<not defined in any public
header>`，同时计入 `checked`（否则 `failures > checked`）。
**自测五项**：真树 PASS / 幽灵宏 FAIL / 错误值 FAIL / 正确值 PASS /
`C` 大写 + `~~~` fence 均识别。
**一处自测缺陷（关键）**：初版断言 FAIL + 宏名 + `<not defined`，
**未断言计数** → 变异 B（幽灵宏不计入 `checked`）**SURVIVED**；
收紧为 `1 of 1 inlined macro` 后 **2/2 KILLED**。
**C0**：无 C 代码改动；`check-doc-macro-values.py` 真树 PASS（142 宏）；
17 个门禁全部 PASS。
报告 `build/SP277-DOC-MACRO-VALUES-GHOST-MACRO.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

