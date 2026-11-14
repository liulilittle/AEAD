import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP250：文档命令真实性门禁——清点 README 与 `docs/*.md` 的命令：'
    '4 个脚本（`build-wsl.sh` / `check-cxx-matrix.sh` / `check-cxx-overhead.sh` / '
    '`check-doc-snippets.sh`）、1 个 `--test-dir`（`build/wsl-release-native`）、'
    '16 个 `--target`，**全部真实存在**。'
    '**一次"看似漂移"**：文档写 `build-wsl.sh release native`，一行式正则只匹配行首单词，'
    '漏掉 `case` 分支的 `debug|release)`，初判"脚本不接受 release"——'
    '实跑 `--help` 确认**接受**，是探针缺陷。'
    '新增 `scripts/check-doc-commands.py`（剥注释 + 脚本/目录/目标存在性）：'
    '**PASS**；探针缺陷修正（`--target` 跨行抓 `.`）。'
    '自测夹具含"注释掉的命令不点名"断言；变异 2/2 KILLED。'
    'build/SP250-DOC-COMMAND-REALITY.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP250 — 文档命令真实性门禁
**清点**：README + `docs/*.md` 中 4 个脚本调用、1 个 `--test-dir`、
16 个 `--target`，全部真实存在（脚本文件存在、目录存在、目标在
`build/wsl-release-native/build.ninja` 中解析得到）。
**一次"看似漂移"**：文档写 `build-wsl.sh release native`，探针正则
`^\\s*(release|...)` 只匹配行首独立单词，漏掉 `case` 分支的 `debug|release)`
→ 初判"脚本不接受 release"。实跑 `bash scripts/build-wsl.sh --help` 确认
用法行写明 `[debug|release] [native|aarch64]`，**接受**——是探针缺陷。
**门禁**：`scripts/check-doc-commands.py`——剥整行注释；
`bash scripts/<name>.sh` → 文件存在；`--test-dir <dir>` → 目录存在；
`--target <name>` → 在 `build.ninja` 输出中。结果 PASS。
**探针缺陷修正**：`--target` 跨行抓取 `cd /mnt/f/AEAD` 的 `.` → 显式跳过 `.`。
**自测**：真树 rc=0；植入缺失脚本/目录/目标 rc=1 且三处点名；
**注释掉的命令不点名**（关键断言）。
**变异 2/2 KILLED**：A（禁用注释剥离）→ `commented-out command must be ignored`；
B（跳过目标检查）→ `missing target must be named`。
**四脚本 `--help` 实跑**：全部 rc=0，用法行与文档调用形式一致。
报告 `build/SP250-DOC-COMMAND-REALITY.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

