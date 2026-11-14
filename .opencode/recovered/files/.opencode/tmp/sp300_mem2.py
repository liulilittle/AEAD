import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-627 \\b 前缀阻止 ./ 匹配（check-doc-commands.py）
[症状] `re.finditer(r'\\b(?:bash|\\./)\\s*(scripts/...)')` 的 `\\b` 在 `./`
     前（`.` 是非单词字符）失败 → 7 个 `./scripts/` 调用**从未被验证**。
[根因] `\\b` 要求单词字符在前，但 `./` 前是空格/`&`/`(` 等非单词字符。
[判据] ① `\\b` 仅用于 `bash` 分支；
     ② 判据：`./scripts/build-all.sh` 必须被验证。
[实测] 修正后 `4 → 8` 个脚本。
[同族] D-623（check-doc-args.py）、D-624（check-doc-values.py）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **The `\\b`-blocks-`./` defect hit a THIRD gate '
    '(`check-doc-commands.py`).** `\\b(?:bash|\\./)` fails before `.` '
    '(non-word char). Use `(?:\\bbash|\\./)` (SP300, D-627).\n'
)
marker = '- **A regex alternation without anchoring to the variable matches any '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

