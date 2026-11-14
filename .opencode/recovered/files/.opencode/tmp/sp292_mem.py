import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP292：`check-doc-args.py` 的 Usage 续行盲区 + `oracle-diff.sh` 真实缺陷——'
    '`usage_declared_args()` 只读 **Usage 首行** → **16 个脚本**的续行标志'
    '**从未被验证**。**修法**：读整个 Usage 块（首行 + `#` 续行）。真树效果：'
    '`checked: 17 → 93`。**修复后暴露真实缺陷**：`oracle-diff.sh` 的 Usage '
    '声明 `--jobs 4` 但分发器无 `--jobs` 分支 → 从 Usage 删除。'
    '**一处实现陷阱**：续行检测误要求 `line[:1] in (\' \', \'\\t\')`，'
    '但续行以 `#` 开头 → 门禁返回空。**变异 1/1 KILLED**。'
    'build/SP292-DOC-ARGS-USAGE-CONTINUATION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP292 — check-doc-args.py 的 Usage 续行盲区与 oracle-diff.sh 真实缺陷
**排查**：`usage_declared_args()` 只读 **Usage 首行** → **16 个脚本**的
续行标志**从未被验证**（`build-wsl.sh` 的 `--clean/--compiler/--jobs/
--no-tests`、`qemu-matrix.sh` 的 `--arm-build/--backends/--native-build/
--timeout/--verbose` 等）。
**修法**：读整个 Usage 块（首行 + `#` 续行，空 `#` 行结束）。真树效果：
`checked: 17 → 93`。
**修复后暴露真实缺陷**：`oracle-diff.sh` 的 Usage 第 18 行声明 `--jobs 4`，
但分发器**无 `--jobs` 分支**（落入 `*)` 错误）→ 从 Usage 删除该标志
（脚本顺序执行，无 `JOBS` 变量与并行逻辑）。
真树 `RESULT: PASS -- all 93 documented argument(s) accepted`。
**一处实现陷阱**：初版续行检测要求 `line[:1] in (' ', '\\t')`——但续行以
`#` 开头（`#   scripts/...`）→ 门禁返回空。改为 `s.startswith('#') and
s != '#'` 后正确。
**自测三项**：真树 PASS（93 个）/ 续行标志被接受 PASS / 续行标志被拒绝 FAIL。
**变异 1/1 KILLED**：A（只读首行）。
**C0**：`bash -n scripts/oracle-diff.sh` rc=0；`check-doc-args.py` 真树 PASS；
17 个门禁全部 PASS。
报告 `build/SP292-DOC-ARGS-USAGE-CONTINUATION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

