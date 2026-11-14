# SP237 — 清空 16 棵 PARTIAL 树：全部重跑至完整执行

## 目标

SP230 建立的 `scripts/check-tree-coverage.sh` 把"树是否被执行过"分成
NOTESTS / GAP / PARTIAL / OK 四态。SP236 把该门禁接进 `build-all.sh` 后，
门禁长期报告 **16 棵 PARTIAL**——它们的 `LastTest.log` 只记录了几条（甚至 1 条），
因为此前多次 `ctest -R 单测` / `ctest -N` / 工具超时中断把日志覆盖成空壳（D-479）。

本轮把 16 棵全部重跑完整套件，使**每棵树的 LastTest.log 记录数 == 注册测试数**。

## 做法

1. **先备份** 16 份 LastTest.log 到 `build/sp237-logs/`（防止重跑中途失败时
   连"曾经跑过"的证据也丢失）。
2. 逐棵 `ctest -j4 --output-on-failure`（跨架构树的模拟器已在各自
   `CMakeCache.txt` 的 `CMAKE_CROSSCOMPILING_EMULATOR` 里，`ctest` 自动使用）。
3. `setsid` 后台跑，轮询至 `ALL-DONE`。

## 结果（`build/sp237-rerun.log`）

| 树 | EXIT | 套件 |
|---|---|---|
| build-c0-san | 0 | 121/121 |
| build-deliver-aarch64 | 0 | 103/103 |
| build-deliver-arm32 | 0 | 100/100 |
| build-deliver-loongarch64 | 0 | 99/99 |
| build-deliver-mips64 | 0 | 99/99 |
| build-deliver-ppc64le | 0 | 100/100 |
| build-deliver-riscv64 | 0 | 101/101 |
| build-deliver-s390x | 0 | 101/101 |
| build-la-lasx-nohw | 0 | 99/99 |
| build-rv-rvv-nocpu | 0 | 99/99 |
| build-rv-sha | 0 | 101/101 |
| build-rv-zkn-nocpu | 0 | 99/99 |
| build-sha-ppc64le | 0 | 100/100 |
| build-sha-s390x | 0 | 101/101 |
| build-ssl3-aarch64 | 0 | 103/103 |
| build-sve2 | 0 | 103/103 |

**16/16 EXIT=0，全部 `100% tests passed, 0 tests failed`**（非零失败计数 0）。

门禁复跑：

```
check-tree-coverage: 30 test-bearing tree(s) checked, 0 gap(s), 0 partial
RESULT: PASS -- every configured tree has been executed in full
```

## 变异测试（第16条）

把 `build-eddsa` 的 LastTest.log 截断成 3 条记录（注册 124）：

| 阶段 | 结果 |
|---|---|
| 基线 | `0 gap(s), 0 partial`，`RESULT: PASS -- every configured tree has been executed in full` |
| 截断为 3 条 | **`PARTIAL build-eddsa tests=124 recorded=3`**，`0 gap(s), 1 partial` |
| 还原 | `0 gap(s), 0 partial`，PASS |

即：门禁**仍能**识别 PARTIAL（不是"因为都是 0 才通过"），且 PARTIAL 按设计不使
门禁失败（只有 GAP 失败）。

## 意义

- 门禁从"16 棵状态不明"变成"30 棵全部有完整执行证据"，`build-all.sh` 阶段 13
  的输出从此可以当作**真实的执行覆盖声明**，而不是一句空话。
- 备份留在 `build/sp237-logs/`，可作为"重跑前状态"的对照。

## 未验证

- 各跨架构树的模拟器与真机一致性（本轮只验证"在模拟器下完整跑通"）。
- 重跑期间宿主负载对个别统计类测试（如 `test_constant_time`）的影响未单独评估。
