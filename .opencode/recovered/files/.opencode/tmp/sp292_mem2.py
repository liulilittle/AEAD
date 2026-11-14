import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-611 usage_declared_args() 漏检 Usage 续行标志（check-doc-args.py）
[症状] `usage_declared_args()` 只读 **Usage 首行** → 16 个脚本的续行标志
     **从未被验证**（`build-wsl.sh` 的 `--clean/--compiler/--jobs/--no-tests`、
     `qemu-matrix.sh` 的 `--arm-build/--backends/--native-build/--timeout/
     --verbose` 等）。
[根因] 只读 `^#\\s*Usage:\\s*.*$` 的首行，未读续行。
[判据] ① 读整个 Usage 块（首行 + `#` 续行，空 `#` 行结束）；
     ② 判据：续行中的 `--flag` 必须被验证。
[实测] 真树 `checked: 17 → 93`。
[同族] D-607（值截断）、D-601（MEMBER 漏检同行多成员）。

## D-612 oracle-diff.sh 的 Usage 声明未实现的 --jobs（真实缺陷）
[症状] `oracle-diff.sh` Usage 第 18 行声明 `--jobs 4`，但分发器**无
     `--jobs` 分支**（落入 `*)` 错误）→ 读者复制该命令会 exit 2。
[根因] Usage 写了未实现的标志；脚本顺序执行，无 `JOBS` 变量。
[判据] ① Usage 声明的标志必须被分发器接受；
     ② 判据：`--jobs` 不得出现在未实现它的脚本的 Usage 中。
[实测] 从 Usage 删除 `--jobs 4` 后门禁 PASS。
[同族] D-575（`check-cxx-matrix.sh` 声明 `--keep` 却从不解析）。

## D-613 续行检测误要求行首空格致门禁返回空（SP292 实现陷阱）
[症状] 初版续行检测要求 `line[:1] in (' ', '\\t')`——但 Usage 续行以 `#`
     开头（`#   scripts/...`）→ 门禁返回空，所有续行标志漏检。
[根因] 误判续行格式（注释块续行以 `#` 开头，非行首空格）。
[判据] ① 续行判定须为 `s.startswith('#') and s != '#'`；
     ② 判据：续行标志必须被读取。
[实测] 修正后 `checked: 17 → 93`。
[同族] D-603（`\\s*` 跨行）、D-602（注释 part 回附）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A Usage-line parser that reads only the first line misses every '
    'flag on a wrapped continuation.** 16 scripts declare flags on '
    'continuation lines (`build-wsl.sh` `--clean/--compiler/--jobs/'
    '--no-tests`, `qemu-matrix.sh` `--arm-build/--backends/--native-build/'
    '--timeout/--verbose`); the gate verified 17 args instead of 93. Read '
    'the whole `#` comment block (SP292, D-611).\n'
    '- **Fixing the Usage-continuation blind spot immediately exposed a real '
    'script defect: `oracle-diff.sh` declared `--jobs 4` in its Usage but '
    'had no `--jobs` branch.** A reader copying that line would get exit 2. '
    'The script runs sequentially (no `JOBS` variable, no parallelism), so '
    'the flag was removed from the Usage rather than implemented (SP292, '
    'D-612).\n'
    '- **Usage continuation lines start with `#`, not a leading space.** '
    'Detecting them with `line[:1] in (\' \', \'\\t\')` returns an empty '
    'block and silently misses every continuation flag; the test is '
    '`s.startswith(\'#\') and s != \'#\'` (SP292, D-613).\n'
)
marker = '- **A fixture that copies only part of the tree'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

