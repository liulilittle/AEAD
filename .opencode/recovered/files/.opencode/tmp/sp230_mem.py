import io

# plan.md
p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = ('- SP230：五棵陈旧 Release 树重建并执行——`build-bench`（0 测试，纯 bench，构建 0/0）、'
        '`build-eddsa` **124/124**、`build-pq` **124/124**、`build-la-lasx` **99/99**、'
        '`build-irc-c0` **80/80**（后两棵用 `setsid` 启动，0 SIGHUP）。新增门禁 '
        '`scripts/check-tree-coverage.sh`（NOTESTS/GAP/PARTIAL/OK 四态 + `--selftest` 四夹具 + '
        '清空 healthy 日志的变异），真实运行 **29 棵测试树 0 GAP**、16 PARTIAL。'
        '**重要发现 D-479**：`ctest -N`/`-R 单测`/`--rerun-failed` **都会覆盖 '
        '`Testing/Temporary/LastTest.log`**，只剩最后一次调用——这解释了多棵树 LastTest '
        '时间戳变成同一分钟且为空；门禁改为读前备份、读后恢复。'
        'build/SP230-TREE-COVERAGE-GATE.md，D-479。\n')
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

# process.md
p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP230 — 陈旧树重跑 + 树覆盖门禁（D-479：ctest 会覆盖 LastTest.log）
五棵陈旧 Release 树重建并执行：`build-bench`（AEAD_BUILD_TESTS=OFF，0 测试，构建 0/0）、
`build-eddsa` **124/124**、`build-pq` **124/124**、`build-la-lasx` **99/99**、
`build-irc-c0` **80/80**（后两棵 `setsid` 启动，0 SIGHUP）。
新增 `scripts/check-tree-coverage.sh`：注册 0 项→NOTESTS；日志缺失/0 记录→GAP；
记录<注册→PARTIAL；相等→OK。`--selftest` 四夹具覆盖全分支 + 变异（清空 healthy 日志
必须变 GAP），实测 PASS；真实运行 **29 棵测试树 0 GAP / 16 PARTIAL**。
**D-479**：写门禁时发现 `ctest -N`（以及 `-R 单测`、`--rerun-failed`）都会把
`Testing/Temporary/LastTest.log` 重写成空壳或最后一次调用的记录——这解释了多棵树
LastTest 时间戳变成同一分钟且内容为空（我的清点脚本干的）。门禁改为读前备份、读后恢复；
日志行形状是 `N/M Test: <name>`（控制台才是 `Test #N:`），匹配错形状会静默数成 0。
报告 `build/SP230-TREE-COVERAGE-GATE.md`，D-479。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

