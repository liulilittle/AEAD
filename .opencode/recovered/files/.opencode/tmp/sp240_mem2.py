import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-494 `local rc=$?` 永远捕获到 0 —— 失败分支整体不可达
[症状] `build-all.sh` 的 `run_stage` 把失败阶段报成 `(rc=0)`；`tls12-interop.sh` /
     `tls13-interop.sh` / `tls12-resume-interop.sh` 共 9 处同型，使"握手失败"分支
     实际不可达（客户端非零退出被当作 rc=0 继续判定）。
[根因] `local rc=$?` 先执行 `local` 内建（状态 0），再赋给 rc ⇒ rc 恒为 0。
     必须写成 `rc=$?`（不声明 local）或 `local rc; rc=$?`。
[判据] ① 凡是要捕获前一条命令状态的，禁止写成 `local rc=$?`；
     ② 审查时按 `grep -rn 'local rc='` 全仓扫描，并确认 `local` 右侧不是
     `$?`/`${PIPESTATUS[n]}`（后两者是"捕获"，前者是"声明"）；
     ③ 变异/负控必须真的触发失败分支，否则"测试通过"只说明分支不可达。
[实测] 修复 10 处（build-all 1、tls12-interop 7、tls13-interop 2、tls12-resume 1），
     `bash -n` 全通过；tls12-interop **68+14 全过**、tls13-interop **42 全过**。
[同族] D-484（锚点失效）、D-485（阈值以下未执行）、D-487（死代码变异）。

## D-495 PARTIAL 记录必须硬失败，否则门禁的 PASS 文本是假的
[症状] SP239 两次自伤：一次 `ctest -R floor_model` 就把某树的 LastTest.log 从
     124 条压成 1 条，而树覆盖门禁仍 rc=0 并打印
     "RESULT: PASS -- every configured tree has been executed in full"。
[根因] 门禁把 PARTIAL 当"警告"（只有 GAP 才 exit 1），但 PASS 文本声称的是
     "executed in full"。每次 ctest 调用都覆盖 LastTest.log（D-479），所以
     recorded < tests 意味着完整套件的证据已被替换，且流水线无阶段重跑它。
[判据] ① 门禁的判定行文本必须与 exit status 一一对应；说"in full"就必须
     在 PARTIAL 时失败；② 需要豁免时必须显式 opt-in（`--warn-partial`），
     且豁免不得覆盖 GAP；③ 自测必须断言判定行本身（`RESULT: FAIL`/`PASS`），
     只断言 rc 会让"改回 PASS 但仍 exit 1"的变异存活（实测两个变异存活）；
     ④ 分支覆盖要单独造夹具：GAP 存在时 partial 分支不执行，该分支上的变异
     会存活（实测存活过一次）。
[实测] 变异 5/5 KILLED；真树截断 → `RESULT: FAIL` rc=1，重跑 124/124 → PASS rc=0。
[同族] D-479（ctest 覆盖 LastTest.log）、D-493（自伤复现）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`local rc=$?` captures the `local` builtin's own status, which is 0 — so every "
    "failure branch guarded by it is unreachable.** `run_stage` in `build-all.sh` reported "
    "failed stages as `(rc=0)`, and nine sites in the TLS interop gates "
    "(`tls12-interop.sh` x7, `tls13-interop.sh` x2, `tls12-resume-interop.sh` x1 with "
    "`${PIPESTATUS[1]}`) treated a non-zero client exit as success, so the handshake-failure "
    "branches could never fire. Write `rc=$?` (no `local`), or `local rc; rc=$?`. Sweep with "
    "`grep -rn 'local rc='` and check whether the right-hand side is a capture (`$?`, "
    "`${PIPESTATUS[n]}`) or a plain declaration (SP240, D-494).\n"
    "- **A gate that prints \"executed in full\" must exit non-zero when the last record is "
    "partial.** `check-tree-coverage.sh` treated PARTIAL as a warning (only GAP exited 1), so "
    "one `ctest -R <one test>` anywhere in the checkout rewrote a tree's LastTest.log from 124 "
    "records to 1 while the gate still printed `RESULT: PASS -- every configured tree has been "
    "executed in full`. PARTIAL now exits 1; the waiver is an explicit `--warn-partial` that "
    "applies only when there are no gaps. Two rules fell out of the mutation round: the selftest "
    "must assert the verdict line itself (`RESULT: FAIL` present, `RESULT: PASS` absent) — two "
    "mutants that turned FAIL back into PASS survived a selftest that only checked `rc` — and "
    "each branch needs its own fixture, because a GAP present in the shared fixture means the "
    "partial branch never executes and a mutant there survives (SP240, D-495).\n"
)
marker = "- **Every ctest invocation overwrites"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

