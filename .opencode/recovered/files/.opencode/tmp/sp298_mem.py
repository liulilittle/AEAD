import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP298：`check-doc-args.py` 的引号未剥离与 `docs/build/` 漏扫——'
    '① 参数捕获 `[^\\s#`]+` **包含尾随引号**（如 `--clean\'`）→ 单引号 '
    'shell 字符串中的命令被误判为参数被拒绝；② `documented_files()` 只扫 '
    '`README.md` 与 `docs/*.md` → `docs/build/`（7 个调用）与 `docs/guide/`'
    '（2 个调用）**从未被验证**。**修法**：参数 `a.strip(\'\\\'"\')`；'
    '`documented_files()` 改 `os.walk`。真树 `93 → 102` 个参数、`4 → 8` 个脚本。'
    '**变异 2/2 KILLED**。build/SP298-DOC-ARGS-QUOTE-STRIP-AND-RECURSIVE-SCAN.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP298 — check-doc-args.py 的引号未剥离与 docs/build/ 漏扫
**排查**：`check-doc-enum-comments.py` 的 `MEMBERISH` 已修（无缺陷）；
`check-doc-macro-values.py` 的 info 字符串仅 `''/c/cpp`（无缺陷）；
`check-doc-api-comments.py` 的 `#ifdef __cplusplus` 处理正确（无缺陷）；
`check-doc-args.py` **两处真实缺陷**。
**缺陷一**：参数捕获 `[^\\s#`]+` **包含尾随引号**（如 `--clean'`）→ 单引号
shell 字符串中的命令（`wsl -e bash -lc '... ./scripts/x.sh ...'`）被误判
为参数被拒绝。
**缺陷二**：`documented_files()` 只扫 `README.md` 与 `docs/*.md` →
`docs/build/`（7 个调用）与 `docs/guide/`（2 个调用）**从未被验证**。
**修法**：① 参数 `a.strip('\\\'"')` 剥离首尾引号；② `documented_files()`
改 `os.walk(docs)` 递归扫描。真树效果：`93 → 102` 个参数（+9）；`4 → 8`
个脚本（+4）；引号已剥离（`--clean` 而非 `--clean'`）。
**自测三项**：真树 PASS（102 个）/ 单引号命令被接受 / guide 文档被拒绝的
参数 FAIL。
**变异 2/2 KILLED**：A（不剥离引号）/ B（只扫顶层 `docs/*.md`）。
**C0**：无 C 代码改动；`check-doc-args.py` 真树 PASS；17 个门禁全部 PASS。
报告 `build/SP298-DOC-ARGS-QUOTE-STRIP-AND-RECURSIVE-SCAN.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

