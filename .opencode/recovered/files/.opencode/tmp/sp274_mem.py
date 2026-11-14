import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP274：`check-doc-commands.py` 的 `--target` 静默跳过——'
    '`known_targets()` 在树未配置时返回**空集**，调用方 `if targets and ...` '
    '真值检查使条件恒假 → `--target` 检查被跳过（rc=0）。'
    '**修法**：`known_targets()` 返回 `(names, found)`，`found=False` 时'
    '**FAIL** 并点名缺失的树（`not checked: build tree '
    'build/wsl-release-native is not configured`）。真树仍 PASS，夹具 FAIL。'
    '**一处自测缺陷（关键）**：初版断言 `not checked: build tree` 前缀 → '
    '变异 B（消息去树名）SURVIVED；收紧为完整路径后 **2/2 KILLED**。'
    'build/SP274-DOC-COMMANDS-TARGET-COVERAGE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP274 — check-doc-commands.py 的 --target 静默跳过
**缺陷**：`known_targets()` 在 `build/wsl-release-native/build.ninja` 不存在时
返回**空集**，调用方 `if targets and tg not in targets` 真值检查使条件恒假
→ `--target` 检查被**静默跳过**（rc=0）。与 D-540（空集通过）同型。
**探针**（`.opencode/tmp/sp274_probe.py`）：无树 → rc=0 PASS（跳过）；
有树 target 缺失 → rc=1 FAIL；有树 target 存在 → rc=0。
**修法**：`known_targets()` 返回 `(names, found)`；`found=False` 时**FAIL**
并点名缺失的树（`not checked: build tree build/wsl-release-native is not
configured`）。真树（树已配置）仍 PASS；夹具（树缺失）现在 FAIL。
**自测四项**：真树 PASS / 无树 FAIL / 有树 target 缺失 FAIL / 有树 target 存在 PASS。
**一处自测缺陷（关键）**：初版断言 `not checked: build tree` 前缀 →
变异 B（消息去掉具体树名）**SURVIVED**；收紧为完整路径
`not checked: build tree build/wsl-release-native is not configured` 后
**2/2 KILLED**。
**C0**：无 C 代码改动；`check-doc-commands.py` 真树 PASS；17 个门禁全部 PASS。
报告 `build/SP274-DOC-COMMANDS-TARGET-COVERAGE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

