import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP245：交叉套件的"文档化排除"与 PARTIAL 判定对齐——'
    '① 核查 `qemu-cross-suite.sh`：对每架构只跑一次完整 ctest，'
    '`CTEST_ARGS` 仅 3 个构造点（-j/-E/--timeout/--output-on-failure），'
    '**无 -N/-R** ⇒ 结构性不产生 PARTIAL；'
    '② 但它暴露 PARTIAL 判定的盲区：套件默认排除 `pq_slhdsa`（SLH-DSA 签名约 1e9 周期，'
    'qemu-user 下跑不完），记录比注册数各少一条，门禁无法区分"被排除"与"被漏跑"。'
    '修法：`qemu-cross-suite.sh` 写 `$BUILD/Testing/Temporary/excluded-tests.txt`；'
    '`check-tree-coverage.sh` 改**按名字比对**（注册名集合 − 记录名集合 = shortfall，'
    'shortfall 中每个名字都须在排除清单内才算完整，否则 PARTIAL + `unexplained-missing=N`）。'
    '按名字而非计数相减是关键——后者会让写错的清单凭空放宽判定。'
    '**变异 2/2 KILLED**：忽略清单 → rc=1 三树全 PARTIAL；清单写入已跑测试 → rc=1（不能当借口）；'
    '还原 sha256 逐字节一致。'
    '**取证自伤（第三次踩 D-479）**：用 `ctest -N` 清点注册数覆盖了交叉树日志，已逐棵重跑恢复。'
    'build/SP245-DOCUMENTED-EXCLUSIONS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP245 — 交叉套件文档化排除与 PARTIAL 判定对齐
**核查结论①**：`qemu-cross-suite.sh` 对每架构只跑一次完整 ctest，
`CTEST_ARGS` 仅 3 个构造点（-j/-E/--timeout/--output-on-failure），
无 -N/-R ⇒ 结构性不产生 PARTIAL。
**核查结论②（真正的盲区）**：套件默认排除 `pq_slhdsa`（SLH-DSA 签名约 1e9 周期，
qemu-user 下跑不完），三棵交叉树记录各比注册数少一条（100/101、99/100、102/103），
PARTIAL 规则如实报出，但门禁无法区分"被排除"与"被漏跑"。
**修法**：① `qemu-cross-suite.sh` 写 `$BUILD/Testing/Temporary/excluded-tests.txt`
（含排除项与理由，无排除时删除，不残留过期声明）；
② `check-tree-coverage.sh` 改按名字比对：注册名集合 − 记录名集合 = shortfall，
shortfall 中每个名字都须在排除清单内才算完整，否则 PARTIAL + `unexplained-missing=N`。
结果：三棵交叉树 `OK ... (documented exclusions: pq_slhdsa)`，门禁 0 gap / 0 partial / PASS。
**变异 2/2 KILLED**：忽略清单 → rc=1 三树全 PARTIAL；
清单写入一条实际已跑的测试 → rc=1（该名字不在 shortfall 里，不能成为借口）。
**取证自伤**：用 `ctest -N` 清点注册数覆盖了交叉树日志（第三次踩 D-479），
已逐棵重跑交叉套件恢复（100/100、99/99、102/102 全 PASS）；
**教训**：清点注册数应从 `CTestTestfile.cmake` 读，不要用 `ctest -N`。
**顺带修正**：`check-tree-coverage.sh` 在同一备份窗口内同时取注册名列表，
避免第二次 `ctest -N` 再次覆盖日志（第一版实现即犯此错）。
报告 `build/SP245-DOCUMENTED-EXCLUSIONS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

