import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-529 收紧参数校验前先查既有调用方——过度严格会破坏合法用法
[症状] 给 `--warmup` 加"正整数"校验后，**`bench_smoke` 测试立刻变红**——
     它用 `--warmup 0`（"无预热"，合法）。给 `--lengths` 拒 0 后，
     与默认列表第一项 `0` 冲突。两次都是**过度严格**。
[根因] 校验规则从"非法值"出发设计，未先枚举**既有合法用法**。
[判据] ① 收紧参数校验前，必须先 `grep` 既有调用方（测试/脚本/文档）
     用了哪些值，把它们列为**合法集**；② 判据：新校验上线后跑一遍
     既有测试，若变红且原因就是新校验，说明校验过严（不是测试错）；
     ③ "0 是否合法"必须按**语义**判断（`--warmup 0`=无预热 ✓、
     `--reps 0`=无意义 ✗、`--lengths 0`=空消息 ✓）——同一数字在不同
     参数下合法性不同，不能一刀切。
[实测] 改 `--warmup` 为 `allow_zero=1`、`--lengths` 允许 0 后 ctest 4/4 通过。
[同族] D-522（夹具必须含目标路径输入）、D-527（变异冗余）。

## D-530 挂死必须显式判为失败——超时不是"仍在运行"，是缺陷
[症状] 变异 A（删除 `*end != '\\0'` 尾随垃圾检查）使 `--reps 65536x`
     解析为 65536 轮 → **挂死**。自测若只等 rc，会把挂死当成
     "仍在运行"而**漏掉**（或卡满超时）。
[根因] 自测用 `subprocess.run(timeout=...)`，超时抛 `TimeoutExpired`，
     若未显式捕获就变成**测试框架异常**，而非"变异被检测"。
[判据] ① 对可能挂死的参数（轮数/迭代数），自测必须**显式捕获超时**
     并判为失败（`must be rejected, not hang`）；② 判据：超时是
     **缺陷证据**，不是"测试未完成"；③ 同族：SP255 `bench_ed25519 -1`
     的 TIMEOUT、本轮 `--reps 65536x` 的 TIMEOUT——两者都是
     `strtoul` 无上限/无尾随检查的后果。
[实测] 显式捕获超时后变异 A **KILLED**（`must be rejected, not hang`）。
[同族] D-528（strtoul 无校验的 benchmark 参数）、D-525（前导 `-` 崩溃）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **Before tightening an argument check, enumerate what existing callers "
    "actually pass.** Requiring a positive integer for `--warmup` broke "
    "`bench_smoke` immediately — it uses `--warmup 0` (\"no warm-up\"), which is "
    "legal. Rejecting 0 in `--lengths` clashed with `0` being the first default "
    "length. Whether 0 is legal is per-argument semantics, not a blanket rule: "
    "`--warmup 0` = no warm-up (valid), `--reps 0` = meaningless (invalid), "
    "`--lengths 0` = empty message (valid). Run the existing tests after any "
    "tightening; if they fail because of the new check, the check is too strict "
    "(SP256, D-529).\n"
    "- **Treat a hang as a failure, explicitly.** Deleting the trailing-garbage "
    "check made `--reps 65536x` parse as 65536 rounds and hang forever. A "
    "selftest that only waits for an exit code either misses that or blocks until "
    "its own timeout. Catch `TimeoutExpired` and assert `must be rejected, not "
    "hang` — a timeout is evidence of the defect, not an incomplete test (SP256, "
    "D-530).\n"
)
marker = "- **A source-text assertion catching a mutant is not proof the behaviour"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

