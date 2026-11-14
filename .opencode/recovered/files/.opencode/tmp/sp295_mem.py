import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP295：`check-doc-enum-comments.py` 的多行注释续行误匹配——'
    '`split_members()` **逐行**调用且**无跨行注释状态** → 多行注释的续行'
    '（不以 `*` 开头，如 `BAR, BAZ */`）被当作成员行处理，`BAR` 误计为成员。'
    '**当前无害**（真树全部续行以 `*` 开头），但**结构性缺陷**。'
    '**修法**：新增 `in_comment` 跨行状态，进入未闭合 `/*` 块后跳过全部续行。'
    '真树 `members: 314`（不变）。**变异 1/1 KILLED**。'
    'build/SP295-ENUM-COMMENTS-MULTILINE-CONTINUATION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP295 — check-doc-enum-comments.py 的多行注释续行误匹配
**排查**：`check-doc-macro-values.py` 的 `join_continuations` 仅匹配行尾
`\\`（字符串内 `\\` 是转义）→ **无缺陷**；`check-doc-enum-comments.py` 的
`split_members()` **逐行**调用且**无跨行注释状态** → **真实缺陷**。
**缺陷**：多行注释续行如 `BAR, BAZ */`（不以 `*` 开头）——门禁的
`s.startswith('*')` 守卫不适用 → `split_members()` 在逗号处分割 → `BAR`
匹配 `MEMBER` → **误计为成员**。当前无害（真树全部续行以 `*` 开头），
但**结构性缺陷**。
**修法**：新增 `in_comment` 跨行状态，进入未闭合 `/*` 块后跳过全部续行
（直至 `*/`）。真树 `members: 314`（不变）、`drift: 0`、PASS。
**自测三项**：真树 PASS（314 个）/ 多行注释续行不计入成员（2 个）/
普通成员仍计数（3 个）。
**变异 1/1 KILLED**：A（无 `in_comment` 状态）。
**C0**：无 C 代码改动；`check-doc-enum-comments.py` 真树 PASS；
17 个门禁全部 PASS。
报告 `build/SP295-ENUM-COMMENTS-MULTILINE-CONTINUATION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

