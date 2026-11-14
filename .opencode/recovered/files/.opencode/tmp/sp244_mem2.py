import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-504 把保护逻辑放在调用点会让"它真的被调用了"成为不可测性质
[症状] SP244 第一版在三个 ctest 调用点各写 `lasttest_backup`/`lasttest_restore`；
     变异（删掉这些调用，回到修复前行为）在五个自测下**全绿存活**。
[根因] 自测只直接测两个辅助函数，从不验证它们在调用点真的被调用——
     保护逻辑分散时，"被调用"是 N 个调用点的性质，没有任何一个自测覆盖。
[判据] ① 保护性逻辑必须收进**一个**包装函数，让性质成为单函数性质；
     ② 自测必须端到端驱动该包装（用 stub 替代被包装的真实命令），
     断言外部可观测状态（此处=日志逐字节不变），而不是只测辅助函数本身；
     ③ 改造后用 `grep` 确认调用点唯一（此处 `cd "$BUILD" && ctest` 只剩一处），
     使"绕过包装"的变异在结构上不可能。
[实测] 包装后变异 KILLED（`FAIL lasttest ... did not preserve`，rc=1）；
     端到端 BEFORE/AFTER recorded=124、sha256 逐字节一致。
[同族] D-495（判定行与 exit status 不一致）、D-499（规则要可证伪）。

## D-505 把命令输出重定向到日志的包装函数会静默破坏下游管道
[症状] `run_ctest_preserving()` 第一版把 ctest 输出 `>"$log"`，
     `AVAILABLE_TESTS=$(run_ctest_preserving ... | sed -n ...)` 读到空 ⇒
     10 个 suite 全被判 "not registered"、门禁从 PASS 变 FAIL（10 skip）。
[根因] 包装函数同时承担"写日志"与"供管道消费 stdout"两个职责，
     只满足前者时后者静默失效（无报错、无警告）。
[判据] ① 若调用方可能管道消费包装函数的 stdout，包装必须 `tee` 而非 `>`；
     ② verbose 判断移到**调用点**（外层 `>/dev/null`），包装函数只负责
     "保存 + tee"，职责单一；③ 门禁从 PASS 变 "N skip" 时，
     先查依赖 stdout 的赋值（如 AVAILABLE_TESTS）是否拿到内容。
[实测] 改 tee 后 SUMMARY: PASS（10/3/8）；日志仍完整落盘。
[同族] D-480（FIFO 在 /mnt/f 不可用）、D-502（ctest -V 行号前缀）。

## D-506 门禁跑完就让目标树 PARTIAL 是结构性张力，必须让门禁自己不制造它
[症状] `perf-floor-gate.sh` 在目标树跑 `ctest -N` 与多次 `ctest -R`，
     每次都覆盖 LastTest.log；SP240 把 PARTIAL 定为硬失败后，
     门禁每次运行都让自己刚跑的树变 PARTIAL（SP239/SP243 各踩一次）。
[根因] 两个门禁互相矛盾：覆盖门禁要求"每次调用都留痕"，
     ctest 的实现是"每次调用都覆盖"；跑覆盖门禁的树恰好是被性能门禁跑过的树。
[判据] ① 任何在**共享树**里跑 ctest 的工具都必须备份/恢复 LastTest.log
     （`check-tree-coverage.sh` SP230 已这么做）；② 该保护必须可被自测
     （见 D-504）；③ 修完用"跑一次该工具 → 跑覆盖门禁"验证不再产生 PARTIAL。
[实测] 修复后跑完整门禁：BEFORE/AFTER 均 124 条、sha256 一致；
     覆盖门禁 0 gap / 0 partial / PASS。
[同族] D-479（ctest 覆盖 LastTest.log）、D-495（PARTIAL 必须硬失败）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **Protection logic written at each call site makes \"it was actually called\" an untestable "
    "property — collapse it into one wrapper and drive that wrapper with a stub.** SP244's first "
    "version put `lasttest_backup`/`lasttest_restore` at all three ctest call sites; a mutant that "
    "deleted those calls (the pre-fix behaviour) survived all five selftests, because they only "
    "exercised the helpers directly. Wrapping the call in `run_ctest_preserving()` turned the "
    "property into a single function's property: the selftest now drives the wrapper with a stub "
    "ctest that rewrites LastTest.log, and asserts the log is byte-identical afterwards. After the "
    "change `grep 'cd \"$BUILD\" && ctest'` finds exactly one site, so a bypass mutant is "
    "structurally impossible (SP244, D-504).\n"
    "- **A wrapper that redirects a command's output to a log silently breaks any caller piping its "
    "stdout.** `run_ctest_preserving() { ... ctest \"$@\" >\"$log\"; }` left "
    "`AVAILABLE_TESTS=$(run_ctest_preserving ... | sed -n ...)` reading nothing, so all ten suites "
    "were judged \"not registered\" and the gate flipped from PASS to FAIL (10 skips) with no error. "
    "Use `tee` (log + stdout) when callers may pipe, and move the verbose decision to the call site "
    "(`>/dev/null` on the outside) so the wrapper has one job. When a gate goes from PASS to \"N "
    "skips\", check the stdout-dependent assignments first (SP244, D-505).\n"
    "- **A gate that runs ctest in a shared tree must preserve `LastTest.log`, or it manufactures "
    "the very PARTIAL state another gate fails on.** `perf-floor-gate.sh` ran `ctest -N` plus "
    "several `ctest -R` calls in the target tree; every call rewrites the log, so after SP240 made "
    "PARTIAL a hard failure the performance gate left the coverage gate red every time it ran. "
    "Verify a fix by running the tool and then the coverage gate: the tree's record count and sha256 "
    "must be unchanged (SP244, D-506; cf. D-479, D-495).\n"
)
marker = "- **Every ctest invocation overwrites"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

