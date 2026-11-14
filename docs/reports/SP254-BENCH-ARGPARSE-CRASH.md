# SP254 — benchmark 参数解析：`-1` 崩溃、`notanumber` 静默跑 0 字节

## 背景

SP253 收尾候选：给 benchmark 的 `size` 参数加脚本层校验（同样的静默兜底）。
本轮先实测 `size` 的行为。

## 一、发现：三种不同的失败模式

`tests/cxx/bench_cxx_overhead.cpp` 的参数解析（修改前）：

```cpp
const std::size_t size =
    (argc > 1) ? (std::size_t)std::strtoul(argv[1], nullptr, 10) : 65536u;
const int reps_i =
    (argc > 2) ? (int)std::strtol(argv[2], nullptr, 10) : 31;
const int reps = reps_i > 0 ? reps_i : 31;
```

| 输入 | 修改前行为 | 严重性 |
|---|---|---|
| `size=notanumber` | 打印 **"0 bytes"**，然后 `seal failed`（rc=1） | **静默错误值** |
| `size=0` | 同上 | **静默错误值** |
| `size=-1` | `strtoul("-1")` = `ULONG_MAX` → `std::length_error` → **core dump**（rc=134） | **崩溃** |
| `reps=notanumber` | 静默用 31（SP253 已修） | 静默兜底 |

**关键差异**：`reps` 有 `reps_i > 0 ? reps_i : 31` 兜底（静默但至少不崩），
`size` **完全没有兜底**——`strtoul` 的 0 被**当作合法值**用，
`-1` 被**当作 `ULONG_MAX`** 用，直接崩溃。

## 二、这不是文档缺陷，是 benchmark 的健壮性缺陷

`docs/performance.md:890-891` 只文档化了 `bench_cxx_overhead 65536 31`
与 `8192 31`——**两个值都合法**（实测 rc=0）。
文档从未展示非法值，所以**不是文档漂移**。
缺陷在 benchmark 自身：它接受崩溃性输入。

## 三、修法

`tests/cxx/bench_cxx_overhead.cpp:122-150`：新增 `parse_positive()`，
替换 `strtoul`/`strtol`：

- 空串 → 拒绝；
- 前导 `-` → 拒绝（`strtoul` 会把它当 `ULONG_MAX`）；
- 非数字后缀（`65536x`）→ 拒绝（检查 `end` 指针）；
- `0` → 拒绝（要求正整数）；
- `argc > 3` → 拒绝（多余参数）。

**C0 编译**：`-Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion
-Wsign-conversion -Wcast-align` 下**零错误零警告**。
两处连带修正：`%d` → `%lu`（`reps` 现在是 `unsigned long`）、
`for (int r = 0; ...)` → `for (std::size_t r = 0; ...)`。

## 四、实测（修改后）

| 输入 | rc | 输出 |
|---|---|---|
| `notanumber 3` | 2 | `error: size needs a positive integer, got 'notanumber'` |
| `-1 3` | 2 | `error: size needs a positive integer, got '-1'`（**不再崩溃**） |
| `0 3` | 2 | `error: size needs a positive integer, got '0'` |
| `65536 notanumber` | 2 | `error: reps needs a positive integer, got 'notanumber'` |
| `65536 0` | 2 | `error: reps needs a positive integer, got '0'` |
| `65536x 3` | 2 | `error: size needs a positive integer, got '65536x'` |
| `65536 31 extra` | 2 | `error: usage: ... [size] [reps]` |
| `65536 31` | 0 | 正常运行 |
| `8192 31` | 0 | 正常运行 |
| （无参数） | 0 | 默认 65536/31 |

## 五、自测与变异

自测（`.opencode/tmp/sp254_selftest.py`）：
1. 断言真实源码含 `parse_positive` 与前导 `-` 守卫；
2. **用项目的严格警告集编译真实源码**（链接 `libaead.a`）；
3. 6 个非法输入全部 rc=2 且点名参数；
4. 合法值 rc=0；
5. **任何非法输入都不崩溃**（输出不含 `terminate`/`Aborted`）。

| 变异 | 结果 |
|---|---|
| A：删除前导 `-` 守卫 | **KILLED**（`the real benchmark does not reject a leading minus`） |
| B：恢复原始 `strtoul` 代码 | **KILLED**（`the benchmark must compile with zero warnings`） |

**变异 B 的失效路径值得记录**：它先被**编译断言**抓住——
旧代码在新类型下触发 `-Werror`，说明**类型变更**本身就是一种防护。

## 六、`--reps` 守卫与 benchmark 守卫的分工

| 层 | 作用 |
|---|---|
| `scripts/check-cxx-overhead.sh`（SP253） | 拒绝非法 `--reps`，**在构建/运行前** |
| `bench_cxx_overhead.cpp`（本轮） | 拒绝非法 `size`/`reps`，**在 benchmark 内** |

两层互补：脚本层保护**脚本调用者**，benchmark 层保护**直接调用者**
（`docs/performance.md` 就文档化了直接调用）。

## 未验证

- 其他 benchmark（`bench_digest`、`bench_x86`、`bench_pq_*`）是否有同样的
  `strtoul` 无校验问题——本轮只查了 `bench_cxx_overhead`。
- `size` 的**上限**未设（如 `--size 100000000000` 会尝试分配 100 GB）——
  未做合理性检查。
- `reps` 的上限未设（`reps 1000000000` 会跑极久）。
