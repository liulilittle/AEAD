import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP276：`check-doc-values.py` 两处盲区——① `case "${1:-}"` 不被识别'
    '（正则 `\\}` 必需，与 D-575 同型）→ `dollarbrace.sh --mode bogus` 未检测；'
    '② 无分发器脚本 → `value_validations` 返回空 dict → 静默通过'
    '（与 D-573 同型）→ `nodisp.sh --mode bogus` 未检测。'
    '**修法**：① 正则改 `\\}` 可选 + 支持 `while` 循环分发器；'
    '② `main()` 前置检查——`validators` 为空且含 `--flag` → FAIL。'
    '**自测五项**：真树 PASS / `${1:-}` 非法值 FAIL / `while` 非法值 FAIL / '
    '无分发器 FAIL / 合法值 PASS。**变异 3/3 KILLED**。'
    'build/SP276-DOC-VALUES-BLIND-SPOTS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP276 — check-doc-values.py 的两处盲区
**盲区**：① `case "${1:-}"` 不被识别（正则 `\\}` 必需，与 D-575 同型）
→ `dollarbrace.sh --mode bogus` 未检测；② 无分发器脚本 → `value_validations`
返回空 dict → 静默通过（与 D-573 同型）→ `nodisp.sh --mode bogus` 未检测。
`whileloop.sh`（`while [ $# -gt 0 ]; do case "$1" in`）已正确检测。
**修法**：① 正则改 `\\}` 可选 + 支持 `while` 循环分发器（与 SP275 一致）；
② `main()` 前置检查——`validators` 为空且文档参数含 `--flag` → **FAIL**
并点名脚本与参数。
**自测五项**：真树 PASS / `${1:-}` 非法值 FAIL / `while` 非法值 FAIL /
无分发器 FAIL / 合法值 PASS。
**变异 3/3 KILLED**：A（`${1:-}` 不识别）/ B（无分发器静默通过）/
C（裸 `$1` 不识别）。
**C0**：无 C 代码改动；`check-doc-values.py` 真树 PASS；17 个门禁全部 PASS。
报告 `build/SP276-DOC-VALUES-BLIND-SPOTS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

