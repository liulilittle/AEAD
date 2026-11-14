import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP300：`check-doc-commands.py` 的 `\\b` 前缀阻止 `./` 匹配——'
    '`re.finditer(r\'\\b(?:bash|\\./)\\s*(scripts/...)\')` 的 `\\b` 在 `./` 前'
    '（非单词字符）失败 → 7 个 `./scripts/` 调用（`docs/build/'
    'VERIFICATION_BUILD.md`）**从未被验证**。**修法**：正则改 `(?:\\bbash|\\./)`。'
    '真树 `4 → 8` 个脚本。**变异 1/1 KILLED**。'
    'build/SP300-DOC-COMMANDS-WORD-BOUNDARY.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP300 — check-doc-commands.py 的 \\b 前缀阻止 ./ 匹配
**排查**：SP299 候选——`check-doc-commands.py` 的 `strip_comments` 是否误删
`#` 注释行中的命令。排查中先发现更严重的 `\\b` 缺陷。
**缺陷**：`re.finditer(r'\\b(?:bash|\\./)\\s*(scripts/...)')` 的 `\\b` 在 `./`
前（`.` 是非单词字符）失败 → 7 个 `./scripts/` 调用（`docs/build/
VERIFICATION_BUILD.md`）**从未被验证**（与 SP298 D-623 同族）。
**修法**：正则改 `(?:\\bbash|\\./)`。真树效果：`4 → 8` 个脚本（+4）。
**自测三项**：真树 PASS / `./scripts/` 存在的脚本被接受 / `./scripts/` 缺失的
脚本被 FAIL。
**变异 1/1 KILLED**：A（`\\b` 阻止 `./`）。
**C0**：无 C 代码改动；`check-doc-commands.py` 真树 PASS；17 个门禁全部 PASS。
报告 `build/SP300-DOC-COMMANDS-WORD-BOUNDARY.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

