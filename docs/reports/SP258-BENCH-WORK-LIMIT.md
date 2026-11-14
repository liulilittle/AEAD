# SP258 — `--reps` × `--lengths` 组合上限：单项合法 ≠ 组合可控

## 背景

SP257 收尾候选：加 `--reps`×`--lengths` 组合上限（防 `--reps 10000 --lengths 4194304`）。

## 一、问题：单项上限挡不住组合爆炸

SP257 给 `--reps`（≤10000）与 `--lengths`（≤4 MiB）各设了上限，
但两者**各自合法**的组合仍可能极久：

| 组合 | 实测 |
|---|---|
| `--reps 9 --lengths <16 个默认>`（默认） | 16.7 s |
| `--reps 10000 --lengths 64` | 1.1 s |
| `--reps 3 --lengths 4194304` | 64.9 s |
| `--reps 10000 --lengths 4194304` | **TIMEOUT >120 s** |
| `--reps 1000 --lengths 4194304` | 110.3 s |
| `--reps 10000 --lengths 1048576` | **TIMEOUT >60 s** |

`--reps 10000 --lengths 4194304` **两项都在上限内**，却挂死——
因为**乘积**才是工作量的度量。

## 二、组合上限取值：一次"太松"的纠正

| `BENCH_MAX_WORK` | `--reps 10000 --lengths 1048576`（10^10） | 结论 |
|---|---|---|
| 10000 × 1 MiB = 10^10 | **通过**（TIMEOUT >60 s） | 太松，弃 |
| **1000 × 1 MiB = 10^9** | **拒绝**（rc=2） | 采用 |

判据：`reps × longest_length ≤ 1000 × 1 MiB`——实测该组合约 1 分钟内完成
（`--reps 1000 --lengths 1048576` 与 `--reps 3 --lengths 4194304` 均 ~65-110 s）。

## 三、修法

`bench/bench_common.c`：

1. `#define BENCH_MAX_WORK ((unsigned long)1000u * 1048576u)`；
2. 选项解析**结束后**（此时 `o->reps` 与 `o->lengths` 都已确定），
   计算 `reps × longest_length`，超限则 rc=2 且**点名两个值**：
   `error: --reps 10000 x --lengths 4194304 exceeds the work limit (1048576000)`。

**为什么放在解析后**：`--reps` 与 `--lengths` 可能以任意顺序出现，
乘积检查必须在两者都解析完之后做一次。

## 四、实测（修改后）

| 组合 | rc |
|---|---|
| `--reps 10000 --lengths 4194304` | **2** |
| `--reps 10000 --lengths 1048576` | **2** |
| `--reps 1000 --lengths 4194304` | **2** |
| `--reps 100000 --lengths 64` | **2**（单项上限） |
| `--reps 9 --lengths <16 个默认>` | 0（16.7 s） |
| `--reps 10000 --lengths 64` | 0（1.1 s） |
| `--reps 3 --lengths 4194304` | 0（65 s） |

**ctest**：bench 相关 **4/4 通过**。

## 五、变异测试

| 变异 | 结果 |
|---|---|
| A：移除组合检查（`if (0)`） | **KILLED**（`--reps 10000 --lengths 4194304 must be rejected, not hang`） |
| B：组合上限提高 100× | **KILLED**（同上——提高后该组合重新通过并挂死） |
| 还原后 | selftest rc=0 |

**两个变异都被"挂死检测"抓住**（SP256 D-530 判据）。

## 六、C0

`aead_perf_bench` 在项目警告集下**零错误零警告**。

## 七、与前两轮的关系

| 轮次 | 修什么 | 例子 |
|---|---|---|
| SP254/255 | **格式**：前导 `-`/尾随垃圾/0 | `-1`、`65536x` |
| SP256 | **格式**（`bench_common`）+ 假标签 | `--reps notanumber` |
| SP257 | **单项量级**：`--reps`/`--lengths` 各自上限 | `--reps 100000000` |
| SP258（本轮） | **组合量级**：乘积上限 | `--reps 10000 --lengths 4 MiB` |

四层递进，缺一不可：格式 → 单项量级 → 组合量级。

## 未验证

- 其他套件（digests/ciphers）的乘积耗时未逐一实测——共用同一上限，
  但最坏组合耗时取决于套件。
- `BENCH_MAX_WORK` 是本机实测（~1 分钟），换机器需重新评估。
- `--warmup` 未纳入乘积（它是每行毫秒，与 reps/lengths 的乘积关系更复杂），
  当前只由 SP257 的 5000 ms 单项上限约束。
