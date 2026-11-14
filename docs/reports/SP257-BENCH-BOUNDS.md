# SP257 — 给 `--reps`/`--warmup`/`--lengths` 加上限：把"多小时挂死"变成立即报错

## 背景

SP256 收尾候选：给 `--reps`/`--lengths` 加上限（防 `--reps 100000000` 跑极久）。

## 一、实测：无上限时的真实代价

| 输入 | 修改前 |
|---|---|
| `--reps 100000` | 1.6 s（尚可） |
| `--reps 100000000` | **TIMEOUT（>30 s）** |
| `--lengths 1048576`（1 MiB，默认最大） | 17 s |
| `--lengths 1073741824`（1 GB） | **TIMEOUT** |

`--reps 100000000` 与 `--lengths 1073741824` 都会**挂死**——
与 `bench_ed25519 -1`、`aead_perf_bench --reps 65536x` 同类，
但这次是**合法数字**（不是尾随垃圾），所以 SP256 的解析修复挡不住。

## 二、上限取值：两次"太松"的纠正

上限不是拍脑袋定的，而是**实测**出来的：

| 上限 | `--lengths <上限> --reps 3` 实测 | 结论 |
|---|---|---|
| 64 MiB | TIMEOUT >90 s | 太松，弃 |
| 16 MiB | TIMEOUT >90 s | 太松，弃 |
| **4 MiB** | **56 s** | 采用（4× 默认最大 1 MiB） |

`--reps` 上限 **10000**（实测 `--reps 10000 --lengths 64` 仅 1.1 s，
而 `--reps 100000` 配 16 个默认长度 >90 s）。
`--warmup` 上限 **5000 ms**（默认 1000；注意 `--warmup` 是**每行**毫秒，
16 个默认长度 × 60 s = 16 分钟，故 60000 弃用）。

**判据**：上限必须让**最坏合法组合**在可接受时间内完成——
不是"能跑完"，而是"不会让人等一小时"。**实测驱动**，不是直觉。

## 三、修法

`bench/bench_common.c`：

1. `bench_parse_nonnegative` → `bench_parse_bounded(s, out, allow_zero, max)`，
   `max != 0` 时拒 `v > max`；
2. `--reps` 用 `BENCH_MAX_REPS = 10000u`；
3. `--warmup` 用 `5000u`；
4. `--lengths` 用 `BENCH_MAX_LENGTH = 4 MiB`。

错误信息**带范围**：`error: --reps needs an integer in [1, 10000], got '...'`。

## 四、实测（修改后）

| 输入 | rc |
|---|---|
| `--reps 10001` / `100000000` | **2** |
| `--warmup 5001` | **2** |
| `--lengths 4194305` / `1073741824` | **2** |
| `--reps 10000 --lengths 64` | 0（1 s） |
| `--warmup 5000 --lengths 64 --reps 3` | 0 |
| `--lengths 4194304 --reps 3` | 0（56 s） |

**ctest**：bench 相关 **4/4 通过**。

## 五、变异测试

| 变异 | 结果 |
|---|---|
| A：`--reps` 上限移除（`max=0`） | **KILLED**（`--reps 10001 must be rejected, not hang`） |
| B：`--lengths` 上限移除 | **KILLED**（`--lengths 4194305 must be rejected, not hang`） |
| 还原后 | selftest rc=0 |

**两个变异都被"挂死检测"抓住**——自测显式把 `TimeoutExpired` 判为失败
（SP256 D-530 的判据），否则上限移除只会让测试**卡住**而不报错。

## 六、C0

`aead_perf_bench` 在项目警告集下**零错误零警告**。

## 未验证

- 其他套件（digests/ciphers）在 at-limit 值下的耗时未逐一实测——
  它们共用同一解析器，上限一致，但最坏组合的耗时取决于套件。
- `--reps` 与 `--lengths` 的**组合**上限未做乘积检查
  （如 `--reps 10000 --lengths 4194304` 会极久）——
  当前只分别限住单项，组合仍可很长。
- 上限值（10000/5000/4 MiB）是**本机实测**的，换机器需重新评估。
