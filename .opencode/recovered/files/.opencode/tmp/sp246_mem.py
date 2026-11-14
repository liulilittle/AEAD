import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP246：覆盖门禁 glob 盲区——`check-tree-coverage.sh` 的 glob 只覆盖 '
    '`build-<name>` 与 `build/wsl-<name>`，而六棵树位于 **`build/<name>`**'
    '（async-usability / sp5-tls / sp5b-asio / sp5b-asio-off / tls-legacy-fix / tsan），'
    '全部已配置已执行却从未被检查。扩为 `build-*/` 与 `build/*/` 后门禁立即报 6 GAP'
    '（顺带修掉原 glob 无尾斜杠会匹配文件的缺陷）。'
    '另四个跑子集的门禁（sp5-tls-gate / tls-legacy-gate / test-async-usability / '
    'test-tls-asio）各写 `excluded-tests.txt`，复用 SP245 按名字比对。'
    '结果：**36 棵测试树 0 gap / 0 partial / PASS**。'
    '**自测补强**：排除逻辑原零覆盖，两个变异全绿存活；新增三条断言后 **2/2 KILLED**。'
    '**夹具缺陷修正**：`add_test(NAME t1 ...)` 被 ctest 当作名字 `NAME`，'
    '改 `add_test(t1 ...)`。'
    '**取证自伤（D-508 第三次）**：清点注册数再用 `ctest -N` 清空了三棵交叉树日志，'
    '已逐棵重跑恢复。build/SP246-COVERAGE-GLOB-BLINDSPOT.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP246 — 覆盖门禁 glob 盲区：六棵隐形树
**全仓扫描**：在共享树跑 ctest 的脚本共 13 个，其中 4 个跑子集
（sp5-tls-gate `-R tls`、tls-legacy-gate `-R 'tls|kdf|sp5|cxx|api_core'`、
test-async-usability `-R`+`-E`、test-tls-asio `-R 'tls_asio|net_echo'`）。
**真正的发现**：门禁 glob `"${ROOT}"/build-* "${ROOT}"/build/wsl-*` 只覆盖
`build-<name>` 与 `build/wsl-<name>`；六棵树位于 `build/<name>`，
从未被检查（async-usability / sp5-tls / sp5b-asio / sp5b-asio-off /
tls-legacy-fix / tsan）。扩为 `build-*/` 与 `build/*/` 后立即报 6 GAP。
**修法**：① 扩 glob（顺带修掉无尾斜杠会匹配文件的缺陷）；
② 四个子集门禁各写 `excluded-tests.txt`（名字从 CTestTestfile.cmake 读，
不用 `ctest -N`），复用 SP245 按名字比对。
结果：**36 棵测试树 0 gap / 0 partial / PASS**，六棵显示
`(documented exclusions: ...)`。
**自测补强**：排除逻辑原零覆盖，两个变异（排除匹配恒真、PARTIAL 不计数）
全绿存活；新增三条断言（文档化排除→OK、未文档化 shortfall→PARTIAL、
清单写已跑测试→PARTIAL）后 **2/2 KILLED**。
**夹具缺陷修正**：`add_test(NAME t1 ...)` 被 ctest 当作名字 `NAME`，
按名字比对永远看不到夹具名字；改 `add_test(t1 ...)`。
**取证自伤（D-508 第三次）**：清点注册数再用 `ctest -N` 清空三棵交叉树日志，
已逐棵重跑各自门禁/完整套件恢复（119/12/15/2/100 等记录）。
报告 `build/SP246-COVERAGE-GLOB-BLINDSPOT.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

