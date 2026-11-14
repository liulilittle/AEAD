# SP256 — `bench_common` 选项解析：`--reps 65536x` 挂死、`--warmup 0` 合法性

## 背景

SP255 收尾候选：排查 `bench_common.c` 的 `--reps`/`--warmup`（`NULL` end）。

## 一、先排除误报：`bench_x86` 的 `--reps` "无效"是另一回事

初测 `bench_x86 --reps 50` 报告 "median of 9 rounds"——`--reps` 完全无效。
排查发现 `tests/x86/bench_x86.c:279` 是 `int main(void)`——**它根本不读 argv**。
这不是参数解析缺陷，是**该 benchmark 不接受选项**。
真正用 `bench_parse_opts` 的是 `bench_ciphers.c` / `bench_digests.c` /
`bench_modes.c`（编译为 `aead_perf_bench`）。

## 二、实测 `aead_perf_bench`：`--reps 65536x` **挂死**

| 输入 | 修改前 | 严重性 |
|---|---|---|
| `--reps notanumber` | rc=0，静默用 3（`< 3` 兜底） | 静默 |
| `--reps 0` | rc=0，静默用 3 | 静默 |
| `--reps 65536x` | **TIMEOUT**（解析为 65536 轮） | **挂死** |
| `--warmup notanumber` | rc=0，静默用 0 | 静默 |
| `--lengths 64x,128` | rc=0，静默按 `[64]` 运行（`end == p` break） | 静默截断 |

`--reps 65536x` 的**挂死**是本轮最严重的发现——与 `bench_ed25519 -1` 同类，
都是 `strtoul` 忽略尾随垃圾 + 无上限。

## 三、修法

`bench/bench_common.c`：

1. 新增 `bench_parse_nonnegative(s, out, allow_zero)`：
   拒空串、前导 `-`、非数字后缀（`*end != '\0'`）；`allow_zero=0` 时拒 0。
2. `--reps` 用 `allow_zero=0`（0 无意义，`< 3` 兜底保留）。
3. `--warmup` 用 `allow_zero=1`——**`--warmup 0` 是合法值**（"无预热"，
   `bench_digests.c:218` 与 `test_bench_digests_legs.c:53` 都用它）。
4. `--lengths` 逐项检查 `end == p` 与尾随垃圾，**允许 0**（`0` 是默认列表第一项）。

**两次自我纠正**（都是"过度严格"）：
- 初版 `--warmup` 要求正整数 → **破坏了 `bench_smoke` 测试**（它用 `--warmup 0`），
  ctest 立即变红。改为 `allow_zero=1`。
- 初版 `--lengths` 拒绝 0 → 但 `0` 是合法长度（默认列表第一项）。改为允许。

**判据**：收紧参数校验时，必须先查**既有调用方**（测试/脚本）用了哪些值，
否则会把合法用法判成非法——这是"过度严格"与"修复"的区别。

## 四、实测（修改后）

| 输入 | rc |
|---|---|
| `--reps notanumber` / `0` / `-1` / `65536x` | **2**（点名 `--reps`） |
| `--warmup notanumber` / `-1` | **2**（点名 `--warmup`） |
| `--lengths 64x,128` / `-1` / `64,,128` | **2**（点名 `--lengths`） |
| `--reps 3/9/50` | 0 |
| `--warmup 0/1000` | 0 |
| `--lengths 0/64/64,128,256` | 0 |

**ctest**：bench 相关 **4/4 通过**（`bench_smoke` 不再回归）。

## 五、变异测试

| 变异 | 结果 |
|---|---|
| A：删除 `*end != '\0'` 尾随垃圾检查 | **KILLED**（自测以 TIMEOUT 判定失败——`65536x` 挂死） |
| B：`--warmup` 跳过校验（恢复 `strtoul(NULL)`） | **KILLED**（`--warmup notanumber must be rejected`） |
| 还原后 | selftest rc=0 |

**变异 A 的失效路径值得记录**：它不是被"rc≠2"抓住，而是被**超时**抓住——
自测显式把 `TimeoutExpired` 判为失败（`must be rejected, not hang`），
否则挂死会被当成"仍在运行"而漏掉。

## 六、C0

`aead_perf_bench` 在项目警告集下**零错误零警告**
（`-Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wsign-conversion
-Wcast-align -Wstrict-prototypes -Wmissing-prototypes`）。
一次 `-Werror=shadow`（内层 `v` 遮蔽外层）已修。

## 未验证

- `bench_digests.c:261` 解析机器生成文件的 `len`（非 argv）未纳入。
- `--lengths` 的**上限**未设（如 `--lengths 1000000000` 会尝试分配 1 GB）。
- `--reps` 的上限未设（`--reps 100000000` 会跑极久）——本轮只保证"尾随垃圾被拒"。
- 其他直接调用 `bench_parse_opts` 的套件（ciphers/digests）未逐个实测非法值，
  但它们共用同一解析器，行为一致。
