import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-625 数值守卫正则交替优先级错误致全标志误判（check-doc-values.py）
[症状] `value_validations()` 的数值守卫正则
     `r'\$\{?VAR\}?[^\n]*\-eq|\-le|\-ge|\-gt|\-lt'` 的 `\-le|\-ge|\-gt|\-lt`
     分支**未锚定到变量** → 任何位置的 `-gt`（如 `while [ $# -gt 0 ]`）都匹配
     → **所有标志被误判为 `positive_int`**。
[根因] 交替运算符优先级：`A|B|C` 中 `B`/`C` 未与变量绑定。
[判据] ① 每个交替分支须锚定到变量；
     ② 判据：`--only smoke` 不得被误判为 `positive_int`。
[实测] 修正后 `--only`/`--log` 为 `None`（非 `positive_int`）。
[同族] D-623（引号未剥离）、D-624（漏扫 docs/build/）。

## D-626 否定模式被误判为枚举（check-doc-values.py）
[症状] `case "${JOBS}" in ''|*[!0-9]*) error` 是**否定模式**（拒绝非数字），
     但门禁把它当作 `enum {''}` → `--jobs 4` 被误判非法。
[根因] token 循环未识别 `''`/`!`/`[!` 否定模式。
[判据] ① 否定模式须跳过 enum 提取；
     ② 判据：`--jobs 4` 须被接受。
[实测] 修正后 `--jobs` 为 `positive_int`，`4`/`16` 合法。
[同族] D-625（数值守卫优先级）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A regex alternation without anchoring to the variable matches any '
    'occurrence of the operator.** `\\-le|\\-ge|\\-gt|\\-lt` unanchored made '
    'every flag `positive_int` (SP299, D-625).\n'
    '- **A negation pattern (`\'\'|*[!0-9]*) is not an enumeration.** The '
    'gate treated it as `enum {\'\'}` and rejected `--jobs 4`. Recognise '
    '`\'\'`/`!`/`[!` as negation and skip enum extraction (SP299, D-626).\n'
)
marker = '- **The same non-recursive `os.listdir` blind spot hit '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

