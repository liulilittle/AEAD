import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP293：`check-doc-pair-consistency.py` 的 `#` 注释剥离与 `docs/guide/` '
    '漏扫——① `code_only()` 只剥离 `/* */`、`//`、`*` 行，**不剥离 `#` 注释**'
    '（CMake/shell 块）→ `# C++ (pulls in aead)` vs `# C++（自动带 aead）` '
    '被视为代码差异；② `dirs` 只扫 `docs/api` 与 `docs`，**漏扫 `docs/guide/`**'
    '（6 对 en/zh）→ `docs/guide/quickstart` 的差异从未被检测。**修法**：'
    '`code_only()` 新增 `#` 剥离（`(^|\\s)#[^\\n]*$`）；`dirs` 增加 '
    '`docs/guide`。真树 `35 → 41` 对。**变异 2/2 KILLED**。'
    'build/SP293-PAIR-CONSISTENCY-HASH-COMMENTS-AND-GUIDE-SCAN.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP293 — check-doc-pair-consistency.py 的 # 注释剥离与 docs/guide/ 漏扫
**排查**：`check-doc-values.py` 无缺陷（29 个值标志与 Usage 无缺口）；
`check-doc-pair-consistency.py` **两处真实缺陷**。
**缺陷一**：`code_only()` 只剥离 `/* */`、`//`、`*` 行——**不剥离 `#` 注释**
（CMake/shell 块）→ `# C++ (pulls in aead)` vs `# C++（自动带 aead）` 被
视为代码差异。
**缺陷二**：`dirs` 只扫 `docs/api` 与 `docs`——**漏扫 `docs/guide/`**（6 对
en/zh）→ `docs/guide/quickstart` 的差异从未被检测。
**修法**：① `code_only()` 新增 `#` 剥离（`(^|\\s)#[^\\n]*$` → `''`，仅行首或
空白后的 `#`，避免误伤字符串内 `#`）；② `dirs` 增加 `docs/guide`。
真树效果：`35 → 41` 对；6 对 guide 文档 0 差异；门禁 PASS。
**自测四项**：真树 PASS（41 对）/ guide `#` 注释差异 PASS / guide 代码差异
FAIL / api `#` 注释差异 PASS。
**变异 2/2 KILLED**：A（不剥离 `#`）/ B（漏扫 `docs/guide/`）。
**C0**：无 C 代码改动；`check-doc-pair-consistency.py` 真树 PASS；
17 个门禁全部 PASS。
报告 `build/SP293-PAIR-CONSISTENCY-HASH-COMMENTS-AND-GUIDE-SCAN.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

