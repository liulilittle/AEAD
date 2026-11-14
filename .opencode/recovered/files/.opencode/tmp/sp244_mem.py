import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP244：门禁不再把目标树跑成 PARTIAL——`perf-floor-gate.sh` 自身在目标树里跑 '
    '`ctest -N` 与多次 `ctest -R`，每次都覆盖 LastTest.log（D-479），'
    '于是每次跑门禁都让自己刚跑的树变 PARTIAL（SP240 已定为硬失败）。'
    '修法：新增 `run_ctest_preserving()` 包装（备份→tee→恢复），'
    '门禁内 ctest 调用点从 3 处收为 **1 处**，`--verbose` 分支无法绕过保存。'
    '**关键决定**：分散在三个调用点各写备份/恢复时，'
    '变异（删掉这些调用）在五个自测下**全绿存活**——自测只测辅助函数、'
    '从不验证它们被调用；收进包装函数后性质变成"一个函数的性质"，'
    '自测改用 stub ctest 端到端驱动，变异 **KILLED**。'
    '两个实现陷阱已纠正：① 包装函数一度只写日志不传 stdout，'
    '使 `AVAILABLE_TESTS` 管道读到空 ⇒ 10 suite 全 SKIP、门禁 FAIL（改 tee）；'
    '② verbose 分支一度在包装内 `>/dev/null` 丢 stdout（改把判断移到调用点）。'
    '自测新增 `run_lasttest_preservation_selftest()`（4 项断言）。'
    '端到端：BEFORE/AFTER 均 recorded=124、sha256 逐字节一致；'
    '门禁 SUMMARY: PASS（10/3/8），树覆盖 0 gap / 0 partial。'
    'build/SP244-GATE-LASTTEST-PRESERVATION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP244 — 门禁不再把目标树跑成 PARTIAL
**根因**：`perf-floor-gate.sh` 在目标树里跑 `ctest -N` 与多次 `ctest -R`，
每次覆盖 LastTest.log（D-479）⇒ 每次跑门禁都让自己刚跑的树变 PARTIAL。
**修法**：新增 `run_ctest_preserving()`（备份→tee→恢复），
门禁内 ctest 调用点从 3 处收为 1 处，`--verbose` 分支无法绕过。
**关键决定**：分散在三个调用点各写备份/恢复时，变异（删掉这些调用）
在五个自测下**全绿存活**——自测只测 `lasttest_backup/restore` 两个辅助函数，
**从不验证它们真的被调用**。收进包装函数后，性质成为"一个函数的性质"，
自测用 stub ctest 端到端驱动（夹具模拟 ctest 把日志改写成只剩本次调用），
变异随即 KILLED；第三个变异（verbose 分支绕过）改造后**结构上不可能**。
**两个实现陷阱**：① 包装函数一度只写日志不传 stdout ⇒ `AVAILABLE_TESTS`
管道读到空 ⇒ 10 suite 全 SKIP、门禁 FAIL（改 `tee`）；
② verbose 分支一度在包装内 `>/dev/null` 丢 stdout（改把判断移到调用点，
包装函数只负责保存+tee）。
**自测**：新增 `run_lasttest_preservation_selftest()`，4 项断言
（普通/verbose 路径逐字节保存、无日志不造备份、无备份时恢复不动日志）。
**端到端**：BEFORE/AFTER 均 recorded=124、sha256 `2f79530e…` 逐字节一致；
门禁 SUMMARY: PASS（correctness 10 / negative 3 / performance 8）；
树覆盖门禁 0 gap / 0 partial / PASS。
报告 `build/SP244-GATE-LASTTEST-PRESERVATION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

