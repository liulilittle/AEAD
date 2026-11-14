import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP299：`check-doc-values.py` 的三处缺陷——① 漏扫 `docs/build/` 与 '
    '`docs/guide/`（与 SP298 D-624 同族）；② `\\b` 前缀阻止 `./` 匹配 + '
    '引号未剥离（与 SP298 D-623 同族）；③ 数值守卫正则交替优先级错误——'
    '`\\-le|\\-ge|\\-gt|\\-lt` 分支**未锚定到变量** → 任何位置的 `-gt` '
    '（如 `while [ $# -gt 0 ]`）都匹配 → **所有标志被误判为 `positive_int`**；'
    '④ 否定模式 `\'\'|*[!0-9]*)` 被误判为 `enum {\'\'}` → `--jobs 4` 被误判'
    '非法。**修法**：`os.walk(docs)`；`(?:\\bbash|\\./)` + `a.strip(\'\\\'"\')`；'
    '数值守卫锚定变量；token 循环识别否定模式。**变异 3/3 KILLED**。'
    'build/SP299-DOC-VALUES-THREE-DEFECTS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP299 — check-doc-values.py 的三处缺陷
**排查**：SP298 候选——`check-doc-values.py` 的 `documented_invocations()`
是否也漏扫 `docs/build/`+引号（与 SP298 同族）。
**缺陷一**：`documented_files()` 只扫 `README.md` 与 `docs/*.md` →
`docs/build/`（7 个调用）与 `docs/guide/`（2 个调用）**从未被验证**。
**缺陷二**：`\\b(?:bash|\\./)` 的 `\\b` 在 `./` 前失败 → `./scripts/` 调用
**从未被验证**；参数捕获 `[^\\s#`]+` **包含尾随引号**（如 `--clean'`）。
**缺陷三**：数值守卫正则 `r'\\$\\{?VAR\\}?[^\\n]*\\-eq|\\-le|\\-ge|\\-gt|\\-lt'`
的 `\\-le|\\-ge|\\-gt|\\-lt` 分支**未锚定到变量** → 任何位置的 `-gt`
（如 `while [ $# -gt 0 ]`）都匹配 → **所有标志被误判为 `positive_int`**。
**缺陷四**：`case "${JOBS}" in ''|*[!0-9]*) error` 是**否定模式**，但门禁
把它当作 `enum {''}` → `--jobs 4` 被误判非法。
**修法**：① `documented_files()` 改 `os.walk(docs)`；② 正则改
`(?:\\bbash|\\./)` + 参数 `a.strip('\\\'"')`；③ 数值守卫锚定变量；
④ token 循环识别否定模式（`''`/`!`/`[!`）。
**自测三项**：真树 PASS（4 个值）/ 递归扫描生效 / 否定模式 `--jobs 4` 被接受。
**变异 3/3 KILLED**：A（只扫顶层）/ B（数值守卫优先级）/ C（无否定模式识别）。
**C0**：无 C 代码改动；`check-doc-values.py` 真树 PASS；17 个门禁全部 PASS。
报告 `build/SP299-DOC-VALUES-THREE-DEFECTS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

