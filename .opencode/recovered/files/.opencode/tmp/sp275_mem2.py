import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-573 无分发器 → 静默接受（check-doc-args.py accepts_unknown）
[症状] `check-doc-args.py` 对无 `case "$1"` 分发器的脚本打印
     `NOTE ... accepted unverified` 并 rc=0 → 文档参数被**静默接受**。
     探针：无分发器 + 文档 `--keep` → rc=0 PASS。
[根因] "无法验证"被当成"接受"——NOTE 不计入 failures。
[判据] ① 无法验证 ≠ 接受：无分发器必须 **FAIL** 并点名脚本与参数数；
     ② 判据：无分发器夹具必须 FAIL。
[实测] 修法后无分发器夹具 rc=1，真树仍 PASS。
[同族] D-571（空集静默跳过）、D-540（空集通过）、D-569（失败传播无覆盖）。

## D-574 Usage 声明的参数从未被验证（check-doc-args.py 盲区）
[症状] `Usage: [--keep]` 但分发器拒绝 `--keep` → 门禁 rc=0 PASS。
     真实缺陷：`check-cxx-matrix.sh` 声明 `--keep` 却从不解析。
[根因] 门禁只检查"文档调用的参数是否被接受"，不检查"脚本声明的参数是否真实存在"。
[判据] ① 新增 Pass 1：遍历 `scripts/*.sh`，解析 `Usage:` 声明的 `--flag`，
     逐个对照分发器；② 拒绝即 FAIL；
     ③ 判据：Usage 声明被拒的夹具必须 FAIL。
[实测] 修法后探针 rc=1，真树仍 PASS（54 参数）。
[同族] D-571（静默跳过）、D-573（静默接受）。

## D-575 正则的 `\}` 必需使 `${1:-}` 形式不被识别
[症状] 正则 `"\\$\\{?1(?::-[^"}]*)?\\}?"` 的 `\}` 必需 →
     `case "${1:-}" in` 不匹配 → `check-cxx-matrix.sh` 误报无分发器。
[根因] `\{?` 使 `{` 可选，但 `\}` 未同步设为可选。
[判据] ① 正则必须同时支持 `"$1"` 与 `"${1:-}"`（`\}` 可选）；
     ② 还要支持 `while [ $# -gt 0 ]; do case ...` 循环分发器；
     ③ 判据：`${1:-}` 夹具必须被识别为分发器。
[实测] 修法后真树 PASS；变异 C（`${1:-}` 不被识别）被自测第 6 项 KILLED。
[同族] D-572（断言前缀）、D-566（自测只打印不判退出码）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **"Cannot be verified" is not "accepted": a gate that prints a NOTE and '
    'exits 0 lets every undocumented flag survive.** `check-doc-args.py` '
    'treated a script with no `case "$1"` dispatcher as accepting its '
    'documented arguments. Make it FAIL, naming the script and the argument '
    'count, so the gap is visible and fixable (SP275, D-573).\n'
    '- **A script\'s own `Usage:` line is part of its contract: every flag it '
    'declares must be accepted by its dispatcher, even when no document '
    'currently passes it.** `check-cxx-matrix.sh` declared `--keep` but never '
    'parsed it. Add a pass that parses each `scripts/*.sh` Usage line and '
    'checks every declared `--flag` against the dispatcher (SP275, D-574).\n'
    '- **A dispatcher regex must accept both `"$1"` and `"${1:-}"` (and the '
    '`while [ $# -gt 0 ]; do case ...` loop form).** A `\}` that was mandatory '
    'while `\{?` was optional made `${1:-}` invisible, misreporting a real '
    'dispatcher as absent. The tell is a fixture using the exact form the gate '
    'fails to parse (SP275, D-575).\n'
)
marker = "- **An empty result set plus a truthiness check"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

