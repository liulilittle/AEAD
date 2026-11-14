import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP301：`check-doc-orphans.py` 漏扫 `examples/`——`all_text` 扫描 '
    'SRC/TESTS/DOCS/BENCH，**不扫 `examples/`** → 一个**仅在 `examples/` '
    '使用**的宏会被误报为孤儿（与 SP291 同族）。当前无害（真树 0 个），'
    '但**结构性缺陷**。**修法**：新增 `EXAMPLES` + `examples_txt`，孤儿判定'
    '检查 `examples_txt`。真树仍 PASS。**变异 1/1 KILLED**。'
    'build/SP301-ORPHANS-EXAMPLES-SCAN.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP301 — check-doc-orphans.py 漏扫 examples/
**排查**：SP300 候选——① 全部门禁的 `\\b(?:bash|\\./)` 同族（仅 3 处，已修）；
② `strip_comments` 误删 `#` 注释行中的命令（真树 0 个）；
③ `check-doc-snippets.sh` glob 漏扫（全部匹配）；
④ `check-doc-pair-consistency.py` 扫描范围（41 对全覆盖）；
⑤ `check-doc-signatures.py` 的 DECL_STAR/DECL 重复匹配（0 个同时匹配）；
⑥ `check-doc-orphans.py` **真实缺陷**。
**缺陷**：`all_text` 扫描 SRC/TESTS/DOCS/BENCH，**不扫 `examples/`** →
一个**仅在 `examples/` 使用**的宏会被误报为孤儿（与 SP291 同族）。
当前无害（真树 0 个此类宏），但**结构性缺陷**。
**修法**：新增 `EXAMPLES = os.path.join(ROOT, 'examples')`，
`examples_txt = all_text(EXAMPLES)`，孤儿判定检查 `examples_txt`。
真树仍 PASS（0 个新孤儿）。
**自测两项**：真树 PASS / 仅在 `examples/` 使用的宏不被报告为孤儿。
**变异 1/1 KILLED**：A（不扫 `examples/`）。
**C0**：无 C 代码改动；`check-doc-orphans.py` 真树 PASS；17 个门禁全部 PASS。
报告 `build/SP301-ORPHANS-EXAMPLES-SCAN.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

