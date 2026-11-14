# SP240 — PARTIAL 记录成为硬失败 + `local rc=$?` 状态捕获缺陷

## 背景

SP239 收尾时两次自伤：一次 `ctest -R floor_model` 就把 `build/wsl-release-native`
的 LastTest.log 从 124 条压成 1 条，而树覆盖门禁**仍然 rc=0 / PASS**。
即门禁的 PASS 文本（"every configured tree has been executed in full"）与事实不符。

根因（D-479 已记录机制）：**每次 ctest 调用都覆盖 LastTest.log**，所以
`recorded < tests` 意味着完整套件的执行证据已被一次更小的调用替换，
而流水线里没有任何阶段会重跑该套件。

## 一、PARTIAL 改为硬失败

`scripts/check-tree-coverage.sh`：
- PARTIAL 与 GAP 一样 `exit 1`；
- 新增显式 `--warn-partial` 恢复旧行为（仅手工单次调用时使用，**不在 `build-all.sh` 任何阶段**）；
- `--warn-partial` 只在 **gap=0** 时生效——GAP 永远不可被豁免；
- 每条路径都打印 `RESULT:` 判定行（此前 `[ "$gaps" -eq 0 ] || exit 1` 会在
  判定行之前退出，导致 grep `RESULT:` 的消费者拿不到判定）。

`scripts/build-all.sh` 阶段 13 注释与头部 usage 同步更新。

## 二、自测补强（否则变异会存活）

原自测只断言 `rc` 与各分类行，**没有断言 `RESULT:` 判定行**——两个把 FAIL
改回 PASS 的变异因此存活。补：
- 主夹具必须出现 `RESULT: FAIL` 且不得出现 `RESULT: PASS`；
- GAP-only 夹具在 `--warn-partial` 下必须仍 FAIL（防"豁免一切"）；
- 补 partial-only 夹具（**gap=0**），因为 GAP 存在时 partial 分支根本不会执行，
  该分支上的变异会存活（实测存活过一次）；
- `--warn-partial` 在完整夹具上必须 rc=0。

## 三、变异测试（5/5 KILLED）

```
MUTANT 1 partial 分支打印 PASS        -> KILLED  (verdict line not produced)
MUTANT 2 --warn-partial 豁免 GAP       -> KILLED  (partial-only verdict line not produced)
MUTANT 3 PARTIAL 计数被吞             -> KILLED  (default did not fail on a partial tree)
MUTANT 4 GAP 计数被吞                 -> KILLED  (--warn-partial exit 0 on a GAP)
MUTANT 5 OK 分支不可达                -> KILLED  (completed fixture tree still rc!=0)
还原后 sha256 与变异前逐字节一致。
```

## 四、连带发现：`local rc=$?` 永远捕获到 0

`run_stage` 用 `local rc=$?` 捕获失败阶段的退出码，而 `local` 内建自身的
状态是 0 ⇒ 任何阶段失败都被报成 `(rc=0)`。同型缺陷共 **10 处**：

| 文件 | 处数 |
|---|---|
| `scripts/build-all.sh`（`run_stage`） | 1 |
| `scripts/tls12-interop.sh` | 7 |
| `scripts/tls13-interop.sh` | 2 |
| `scripts/tls12-resume-interop.sh`（`${PIPESTATUS[1]}` 同型） | 1 |

后果：TLS 互操作门禁里所有"握手失败"分支实际不可达——客户端进程即使
非零退出也被当作 rc=0 继续判定。修复为 `rc=$?`（不声明 local）。

**变异证据**：`tls12-interop.sh` **68+14 全过**、`tls13-interop.sh` **42 全过**，
修复前后结论一致（说明此前并非靠运气过关，而是失败分支从未被触发）。

## 五、真树上的红/绿

| 状态 | 门禁输出 | rc |
|---|---|---|
| `wsl-release-native` 记录截断为 1/124 | `RESULT: FAIL -- 1 tree(s) have a partial last record…` | **1** |
| 重跑完整套件（124/124）后 | `RESULT: PASS -- every configured tree has been executed in full` | **0** |

## 未验证

- `build-all.sh` 完整 13 阶段未整跑（`--quick` 单次也超 590 s 工具时限）；
  阶段 13 的 `run_stage` 调用与 `run_stage`/`summary` 逻辑已逐字复刻验证。
- `tls12-resume-interop.sh` 未实跑（其修复与另两个同型，`bash -n` 通过）。
