# SP244 — 门禁不再把目标树跑成 PARTIAL

## 背景

SP243 收尾时指出一处**结构性张力**：`perf-floor-gate.sh` 自身在目标树里跑
`ctest -N` 与多次 `ctest -R <suite>`，而每次 ctest 调用都会覆盖
`Testing/Temporary/LastTest.log`（D-479）。SP240 已把 PARTIAL 定为硬失败，
于是**每次跑门禁都会让自己刚跑的那棵树变 PARTIAL**，需要人工重跑恢复。
SP239/SP243 各踩过一次。

## 一、根因与修法

门禁内共 3 处 ctest 调用点（`ctest -N`、`run_ctest_suite` 的两个分支）。
修法沿用 `check-tree-coverage.sh`（SP230）已验证的模式：**备份 → 跑 → 恢复**。

但关键决定是**把备份/恢复收进一个包装函数** `run_ctest_preserving()`，
而不是在三个调用点各写一遍。原因见下节——分散写法让该性质**不可测**。

现在门禁内只剩**一个** ctest 调用点（包装函数内），`--verbose` 分支无法
绕过保存。

## 二、为什么分散写法不够（本轮最重要的发现）

第一轮实现是在三个调用点各写 `lasttest_backup` / `lasttest_restore`。
变异测试：把这三对调用删掉（即回到修复前行为），**五个自测全绿**——
因为自测只直接测 `lasttest_backup/restore` 两个辅助函数，
**从不验证它们真的被调用**。

改为包装函数后，性质变成"一个函数的性质"，自测可以用 **stub ctest**
端到端驱动它：夹具 ctest 模拟真实行为（把 LastTest.log 改写成只剩本次调用），
然后断言日志逐字节不变。变异随即 **KILLED**。

第三个变异（`--verbose` 分支保留一个未保存的 ctest 调用）在改造后
**结构上不可能**——`grep 'cd "$BUILD" && ctest'` 现在只有一处，就在包装函数内。

## 三、两个实现陷阱（都已纠正）

1. **包装函数一度把 ctest 输出只写日志、不传 stdout**：`AVAILABLE_TESTS`
   是 `run_ctest_preserving ... | sed -n ...` 的管道， stdout 为空 ⇒
   所有 suite 被判为 "not registered" ⇒ **10 个 suite 全 SKIP、门禁 FAIL**。
   改为 `tee`（既写日志又过 stdout）。
2. **verbose 分支一度在包装函数内部用 `>/dev/null` 丢弃 stdout**，
   同样破坏管道。最终把 verbose 判断移到**调用点**（`>/dev/null` 加在外层），
   包装函数只负责"保存 + tee"，职责单一。

**排障教训**：门禁从 PASS 变 FAIL（10 skip）时，先看
`AVAILABLE_TESTS` 是否为管道消费 stdout——**把输出重定向到日志的包装函数
会静默破坏下游管道**。

## 四、变异测试

| 变异 | 分散写法（改造前） | 包装函数（改造后） |
|---|---|---|
| 删除 `run_ctest_preserving` 内的备份/恢复 | **存活**（5 自测全绿） | **KILLED**（`FAIL lasttest ... did not preserve`，rc=1） |
| `--verbose` 分支绕过包装 | **存活** | 结构上不可能（唯一调用点） |
| 还原后 sha256 | —— | 与变异前逐字节一致 |

自测新增 `run_lasttest_preservation_selftest()`：stub ctest + 4 项断言
（普通路径逐字节保存 / verbose 路径保存 / 无日志时不造备份 /
无备份时恢复不动日志）。

## 五、端到端验证

```
BEFORE  recorded=124  sha256=2f79530e…
[跑完整门禁]
AFTER   recorded=124  sha256=2f79530e…   ← 逐字节一致
门禁    SUMMARY: PASS（correctness 10 / negative 3 / performance 8）
树覆盖门禁 0 gap(s), 0 partial / PASS
```

修复前同样的运行会留下 `recorded=1`（PARTIAL），需要人工重跑该树恢复。

## 未验证

- 其他会跑 ctest 的脚本（`build-wsl.sh`、`qemu-cross-suite.sh`、
  `check-tree-coverage.sh`）在**它们自己**的树里同样会覆盖 LastTest.log；
  本轮只修了 `perf-floor-gate.sh`。`build-wsl.sh` 跑的是完整套件
  （覆盖后仍是完整记录，不产生 PARTIAL），`check-tree-coverage.sh` 已有
  备份/恢复；但 `qemu-cross-suite.sh` 的多次调用是否留下 PARTIAL 未逐树核对。
- 并发运行两个门禁时 `lasttest-gate-$$.bak` 用 PID 区分，理论上安全，
  但未做并发实测。
