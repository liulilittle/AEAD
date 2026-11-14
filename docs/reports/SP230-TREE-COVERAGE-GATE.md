# SP230 — 陈旧 Release 树重跑；把"树是否执行过"变成可变异测试的门禁

## 动机

SP224 把"从未执行（无 LastTest.log）"清成 0，SP229 让三棵 Debug 树转绿。本轮处理
最后一批**陈旧**树（LastTest 停在 10-27…11-05），并把 SP224/SP229 用的临时清点
脚本固化成一个可复用、可变异测试的门禁。

## 一、五棵陈旧树重建并执行

| 树 | 配置 | 结果 |
|---|---|---|
| `build-bench` | `AEAD_BUILD_TESTS=OFF` | 构建 0 error / 0 warning；注册 0 项（纯 bench 树，无测试可跑） |
| `build-eddsa` | Release | **124/124 PASS** |
| `build-pq` | Release | **124/124 PASS** |
| `build-la-lasx` | Release + LoongArch LSX | **99/99 PASS**（`setsid` 启动，0 SIGHUP） |
| `build-irc-c0` | Release，无 bench | **80/80 PASS**（`setsid` 启动，0 SIGHUP） |

证据：`build/sp230-*.log`、`.opencode/tmp/sp230_run.sh`、`.opencode/tmp/sp230_bg.sh`。

## 二、新门禁 `scripts/check-tree-coverage.sh`

对每棵含 `CMakeCache.txt` 的树：

- 注册 0 项 → `NOTESTS`（如 `build-bench`，不算缺口）；
- `Testing/Temporary/LastTest.log` 缺失或**记录 0 项** → `GAP`（从未执行）；
- 记录数 < 注册数 → `PARTIAL`（跑过全套，但最后一次 ctest 调用是部分的）；
- 记录数 == 注册数 → `OK`。

`--selftest` 用四个夹具树覆盖全部分支，含一个变异（把 healthy 的日志清空 → 必须
变成 GAP）：

```
NOTESTS  build-benchonly   (0 tests registered)
GAP      build-emptylog    tests=3  LastTest.log records 0 tests
OK       build-healthy     tests=1  recorded=1
GAP      build-neverrun    tests=2  LastTest.log records 0 tests
PARTIAL  build-partial     tests=3  recorded=1 (last invocation was partial)
SELFTEST: PASS
```

真实运行：

```
check-tree-coverage: 29 test-bearing tree(s) checked, 0 gap(s), 16 partial
RESULT: PASS (no never-run tree; 16 tree(s) have a partial last record)
```

## 三、重要发现（D-479）：**任何 ctest 调用都会覆盖 `LastTest.log`**

写门禁时发现的：`ctest -N`（只列测试）也会把 `Testing/Temporary/LastTest.log`
重写成只有 `Start testing / End testing` 的空壳。证据链：

1. 夹具里 `healthy` 树的日志明明写了 `1/1 Test: t1 ... Passed`，门禁却报 GAP；
2. 直接 `cat` 该日志 → 内容变成空壳，时间戳是门禁运行的那一刻；
3. 由此回解释了 SP229/SP230 期间多个树的 LastTest 时间戳变成同一分钟（04:49）
   且内容为空——那是我的清点脚本里 `ctest -N` 干的，不是真的有谁跑了测试。

**影响**：任何"这棵树跑过吗"的判断都不能用 LastTest.log 单独做依据，除非先确认
之后没有别的 ctest 调用（`-N`、`-R 单测`、`--rerun-failed` 都会覆盖）。门禁因此
在读日志前**备份、读完后恢复**。

## 未验证

- 16 棵 `PARTIAL` 树的完整套件证据在 `build/*.log` 里，但不在 LastTest.log 里；
  本轮未逐棵重跑（它们在本会话早前都已全量跑过并留有日志）。
- MSVC 腿（无 cl.exe）。
