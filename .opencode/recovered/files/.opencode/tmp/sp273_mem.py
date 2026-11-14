import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP273：文档/代码一致性门禁接入构建流程——17 个门禁**从未在构建中执行**'
    '（仅手工调用）。新增聚合脚本 `scripts/check-doc-gates.sh`（任一失败 → '
    '聚合 exit 1）+ `build-all.sh` **第 14 阶段**注册 → '
    '`RESULT: PASS -- all 17 documentation/code gates passed`。'
    '**SP272 回归修正**：`check-header-self-containment.sh` 残留 '
    '`cd "$(dirname "$0")/.."` → 自测夹具从未被测，删除后夹具真正参与。'
    '**一处自测缺陷（关键）**：初版自测只打印输出、不检查退出码 → 变异 A/B/C '
    '全部 SURVIVED；改断言四项（注册/PASS/失败传播/列表覆盖）后 **3/3 KILLED**。'
    '**一处变异缺陷**：变异 C 初版 `if false; then` 只抑制打印、`exit 1` '
    '仍在块内 → 改替换整个失败分支为 `exit 0` 后才有效。'
    'build/SP273-DOC-GATES-REGISTRATION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP273 — 文档/代码一致性门禁接入构建流程
**清点**：19 个 `check-*.py` + 6 个 `check-*.sh`；其中 **17** 个文档/代码
一致性门禁，接入状态 **0/17**（仅 `check-tree-coverage.sh` 是第 13 阶段）。
**新聚合脚本** `scripts/check-doc-gates.sh`：按顺序运行 17 个门禁，
任一失败 → 聚合 `exit 1`；`build-all.sh` 新增**第 14 阶段**注册
→ `RESULT: PASS -- all 17 documentation/code gates passed`。
**SP272 回归修正**：`check-header-self-containment.sh` 残留
`cd "$(dirname "$0")/.."` → 自测在夹具目录运行时门禁始终审计真树（33 个），
夹具从未被测；SP272 报告"PASS"基于真树（真树本就通过），夹具从未参与。
删除 `cd` 行，保留 `ROOT="${1:-$(pwd)}"` 覆盖。
**自测四项**：① `build-all.sh` 注册聚合阶段；② 聚合真树 PASS；
③ **注入失败门禁 → 聚合 rc=1**（失败传播）；④ **删门禁 → 不再运行**（列表覆盖）。
**一处自测缺陷（关键）**：初版自测只**打印**聚合输出、不检查退出码
→ 变异 A（删注册）/B（删门禁）/C（聚合恒 `exit 0`）**全部 SURVIVED**；
改断言四项后 **3/3 KILLED**。
**一处变异缺陷**：变异 C 初版用 `if false; then` 只抑制打印、`exit 1`
仍在块内 → 不是有效变异；改为替换整个失败分支为 `exit 0` 后才真正破坏退出路径。
**C0**：无 C 代码改动；`bash -n scripts/build-all.sh` rc=0；17 个门禁全部 PASS。
报告 `build/SP273-DOC-GATES-REGISTRATION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

