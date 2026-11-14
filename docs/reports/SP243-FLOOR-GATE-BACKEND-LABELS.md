# SP243 — perf-floor-gate 报告补后端标签（§1.9 合规）

## 背景

SP242 把"基准必须声明后端"写成 `docs/performance.md` §1.9。本轮按该规则核查
`docs/perf-floor-gate.md` 的 floor 报告，初判"已按 soft + 各加速后端分别记录"，
**逐表核对后发现一处真实违规**。

## 一、发现：digest 行只标 `auto(norm)`，不说是哪个 tier

修复前的一次完整运行：

```
sha-512      auto(norm) cpb=2.347457  floor=2.0602   ratio=1.1394  PASS
sha3-256     auto(norm) cpb=4.084137  floor=4.3800   ratio=0.9325  PASS
sha3-512     auto(norm) cpb=7.561155  floor=8.2800   ratio=0.9132  PASS
blake2b      auto(norm) cpb=1.909079  floor=1.8500   ratio=1.0319  PASS
```

而 x86 侧的行**一直**是命名的（`gfni(norm)`、`avx512(norm)`、`public-api`）。
digest 侧的 `auto` 不是同一个东西：digest 分发器**按算法**选不同 tier
（SHA-512→`avx2`、SHA3/SHAKE→`bmi`、BLAKE2b→`soft`），且有三个 tier 是
`auto=0`（`avx512`、`blake2-avx2`、`ppc-sha`）。因此 `auto` 标签**没有说明
测的是哪条路径**——正是 §1.9 禁止的形态。

而 tier 是可观测的：`test_digest_dispatch`（门禁本就运行它）在
`AEAD_TEST_VERBOSE=1` 下打印 `dispatch: <算法> -> <tier>`。

## 二、修复：从 dispatch 日志读取 tier 并标注

`scripts/perf-floor-gate.sh` 新增 `digest_tier_from_dispatch_log()`，
`perf_add_digest()` 用它把行标签从 `auto(norm)` 改为 `<tier>(norm)`：

```
sha-512      avx2(norm) cpb=2.349156  floor=2.0602   ratio=1.1403  PASS
sha3-256     bmi(norm)  cpb=4.107907  floor=4.3800   ratio=0.9379  PASS
sha3-512     bmi(norm)  cpb=7.563790  floor=8.2800   ratio=0.9135  PASS
blake2b      soft(norm) cpb=1.906363  floor=1.8500   ratio=1.0305  PASS
```

日志缺失时回退到 `auto(norm)`——**诚实地**说明该行没有验证具体路径，
而不是编一个 tier 名。

## 三、两个实现陷阱（都已纠正）

1. **ctest `-V` 输出带行号前缀**：日志实际是 `75: dispatch: SHA-512     -> avx2`，
   按 `$1..$4` 取字段会全落空（`$1` 是 `75:`）。改为 `index()` 定位子串后切分。
2. **`printf` 多参数只写第一行**：自测夹具用
   `printf 'a\n' 'b\n' 'c\n' > file` 只写出 `a`，导致三条断言里有两条对着
   不存在的行跑，**自测一开始是红的**。改为每行一个 `printf`。

## 四、自测补强（否则变异会存活）

原有三个自测（classification / summary / coverage）全部使用合成输入，
**从不调用** `digest_tier_from_dispatch_log`——第一轮变异（把 tier 输出丢弃）
因此**存活**。新增 `run_tier_lookup_selftest()`，用带行号前缀的夹具日志驱动
真实函数，断言：SHA-512→`avx2`、SHA3-256→`bmi`、BLAKE2b→`soft`、
非门禁算法返回空、日志缺失返回空。

## 五、变异测试

| 变异 | 修复前 | 修复后 |
|---|---|---|
| 丢弃 tier 输出（回退 auto） | **存活**（三个旧自测全绿） | **KILLED**（新自测 rc=1） |
| 所有 digest 行硬写 `auto(norm)` | —— | 报告失去 tier（即修复前行为） |
| 还原后 sha256 | —— | 与变异前逐字节一致 |

另：`perf-floor-gate.sh --selftest` **ALL PASS**（56/56 覆盖 + 5 项 tier 断言）；
完整门禁重跑 **SUMMARY: PASS**（10 正确性 / 3 反证 / 8 性能全过）。

## 六、文档同步

`docs/perf-floor-gate.md` 新增后端标签说明表（`gfni(norm)` / `avx512(norm)` /
`public-api` / `<tier>(norm)` / `auto(norm)` 各自含义），并说明三个 `auto=0`
tier 的存在正是该标签必要的理由。

## 未验证

- 交叉树（aarch64/riscv64 等）上 `digest_dispatch` 的日志格式是否与 x86 一致
  未逐树核对；若格式不同，标签会回退为 `auto(norm)`（不会报错，但也不会错标）。
- `<tier>(norm)` 的 tier 取自**本次运行**的 dispatch 日志；若日志缺失，行会回退
  到 `auto`，此时该行不满足 §1.9（已如实标注，不假装满足）。
