import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-576 check-doc-values.py 的 ${1:-} 形式不被识别（同族 D-575）
[症状] `value_validations()` 用 `case\\s+"\\$1"\\s+in` 正则 →
     `case "${1:-}" in` 不匹配 → `dollarbrace.sh --mode bogus` 未检测（rc=0）。
[根因] 与 D-575 同型：正则不支持 `${1:-}` 形式。
[判据] ① 所有解析 `case "$1"` 的门禁必须共用同一正则（`\\}` 可选 +
     `while` 循环形式）；② 判据：`${1:-}` 夹具必须被识别。
[实测] 修法后 `dollarbrace.sh --mode bogus` → rc=1 FAIL。
[同族] D-575（check-doc-args.py 同型）、D-573（静默接受）。

## D-577 check-doc-values.py 无分发器静默通过（同族 D-573）
[症状] 无分发器脚本 → `value_validations` 返回空 dict →
     `nodisp.sh --mode bogus` 未检测（rc=0）。
[根因] 与 D-573 同型：空 validator 集被当成"无值标志"。
[判据] ① `validators` 为空且文档参数含 `--flag` → **FAIL**；
     ② 判据：无分发器夹具必须 FAIL。
[实测] 修法后 `nodisp.sh --mode bogus` → rc=1 FAIL。
[同族] D-573（check-doc-args.py 同型）、D-571（空集静默跳过）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **The same dispatcher regex must be shared by every gate that parses '
    '`case "$1"`: a per-gate copy drifts and misses forms.** '
    '`check-doc-values.py` still used the bare `case "$1"` pattern, so '
    '`case "${1:-}"` was invisible and an illegal value went undetected. The '
    'pattern must accept `"$1"`, `"${1:-}"`, and the `while [ $# -gt 0 ]; do '
    'case ...` loop form (SP276, D-576).\n'
    '- **An empty validator set is not "no value flags": a script with no '
    'recognisable dispatcher must FAIL when the docs pass it a value flag.** '
    '`value_validations()` returned `{}` both for "no dispatcher" and "no '
    'value flags", so `nodisp.sh --mode bogus` passed. FAIL when the set is '
    'empty and the documented args contain a `--flag` (SP276, D-577).\n'
)
marker = '- **"Cannot be verified" is not "accepted"'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

