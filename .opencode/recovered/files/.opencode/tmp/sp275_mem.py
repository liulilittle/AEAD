import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP275：`check-doc-args.py` 三处盲区——① 无 `case "$1"` 分发器 → '
    '文档参数**静默接受**（NOTE accepted unverified，rc=0）；② `Usage:` 声明'
    '的参数从未验证（`Usage: [--keep]` 但分发器拒绝 → rc=0 PASS）；'
    '③ `case "${1:-}"` 形式不被识别（`\\}` 必需）→ `check-cxx-matrix.sh` 误报。'
    '**真实缺陷**：`check-cxx-matrix.sh` 声明 `--keep` 却从不解析。'
    '**修法**：① 无分发器 → FAIL；② 新增 `usage_declared_args()` + Pass 1；'
    '③ 正则改 `\\}` 可选 + 支持 `while` 循环分发器；④ 实现 `--keep` + 默认清空。'
    '**一处自测缺陷（关键）**：初版未覆盖 `${1:-}` 形式 → 变异 C SURVIVED；'
    '补第 6 项后 **3/3 KILLED**。build/SP275-DOC-ARGS-BLIND-SPOTS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP275 — check-doc-args.py 的三处盲区
**盲区**：① 无 `case "$1"` 分发器 → 文档参数**静默接受**（rc=0）；
② `Usage:` 声明的参数从未验证（`Usage: [--keep]` 但分发器拒绝 → rc=0）；
③ `case "${1:-}"` 形式不被识别（`\\}` 必需）→ `check-cxx-matrix.sh` 误报。
**真实缺陷**：`check-cxx-matrix.sh` 的 `Usage:` 声明 `--keep` 却**从不解析**
（无 `$1` 读取，`OUT_DIR` 从不清空）。
**修法**：① 无分发器 → **FAIL**；② 新增 `usage_declared_args()` + Pass 1
（遍历 `scripts/*.sh`，解析 `Usage:` 声明的 `--flag`，逐个对照分发器）；
③ 正则改 `\\}` 可选 + 支持 `while [ $# -gt 0 ]; do case ...` 循环分发器；
④ `check-cxx-matrix.sh` 实现 `--keep`（保留 `OUT_DIR`）+ 默认清空 + 未知参数
`exit 2`。
**自测六项**：真树 PASS / 无分发器 FAIL / Usage 声明被拒 FAIL /
`while` 循环分发器 PASS / `case "$1"` PASS / `case "${1:-}"` PASS。
**一处自测缺陷（关键）**：初版未覆盖 `${1:-}` 形式 → 变异 C SURVIVED；
补第 6 项后 **3/3 KILLED**。
**C0**：无 C 代码改动；`check-doc-args.py` 真树 PASS（54 参数）；
17 个门禁全部 PASS；`check-cxx-matrix.sh --bogus` rc=2、`--keep`/`plain` rc=0。
报告 `build/SP275-DOC-ARGS-BLIND-SPOTS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

