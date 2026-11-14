# SP255 — 其他 benchmark 的参数解析：`-1` 超时、`65536x` 静默截断

## 背景

SP254 收尾候选：排查其他 benchmark 是否有同样的 `strtoul` 无校验问题。

## 一、扫描结果

扫全 20 个 benchmark 源文件，找 `strtoul`/`strtol`/`atoi` 无校验的调用：

| 文件 | 行 | 参数 | 校验 |
|---|---|---|---|
| `tests/digest/bench_digest.c` | 211, 214 | `len`, `reps` | **无**（`NULL` end） |
| `tests/pubkey/bench_ed25519.c` | 32, 33 | `iters`, `msg_len` | **无**（`NULL` end） |
| `bench/bench_digests.c` | 261 | 文件解析 | 上下文不同（机器生成文件，非 argv） |

`bench/bench_common.c:62` 是**正确范例**（检查 `end == env || *end != '\0' || v < 0`）。

## 二、实测：比 SP254 更严重

### `bench_digest`

| 输入 | 修改前 | 严重性 |
|---|---|---|
| `notanumber` | rc=0，**静默用默认 1024** | 静默错误值 |
| `-1` | rc=1，**"out of memory"** | 误导性错误 |
| `0` | rc=0，静默用默认（`len < 1024` 兜底） | 静默 |
| `65536x` | rc=0，**静默按 65536 运行** | **截断** |

### `bench_ed25519`

| 输入 | 修改前 | 严重性 |
|---|---|---|
| `notanumber` | rc=0，**iterations=0**（跑零次迭代） | 静默无操作 |
| `-1` | **TIMEOUT**（无限循环） | **挂死** |
| `0` | rc=0，iterations=0 | 静默无操作 |
| `65536x` | rc=0，**静默按 65536** | 截断 |

`bench_ed25519 -1` 的 **TIMEOUT** 是最严重的：`strtoul("-1")` = `ULONG_MAX`，
转成 `unsigned` 后是 `4294967295` 次迭代——**实际上永远不会结束**。

## 三、这不是文档缺陷

`docs/performance.md:846,859,860,1036` 文档化 `bench_digest` **不带参数**；
`bench_ed25519` 未在文档中出现。两者都只用默认值（实测 rc=0）。
缺陷在 benchmark 自身接受崩溃性/挂死性输入。

## 四、修法

两个文件都改成严格解析（与 SP254 的 `parse_positive` 同构）：
检查 `end == argv[i]`（无数字）、`*end != '\0'`（尾随垃圾）、
`v == 0UL`（零）、`argv[i][0] == '-'`（前导负号），错误信息**点名参数**。

**C0**：`bench_digest` / `bench_ed25519` 在项目警告集下**零错误零警告**。

## 五、实测（修改后）

| 输入 | `bench_digest` | `bench_ed25519` |
|---|---|---|
| `notanumber` | rc=2 `buffer length needs...` | rc=2 `iterations need...` |
| `-1` | rc=2 `buffer length needs...` | rc=2 `iterations need...` |
| `0` | rc=2 `buffer length needs...` | rc=2 `iterations need...` |
| `65536x` | rc=2 `buffer length needs...` | rc=2 `iterations need...` |
| `1024` / `10` | rc=0 | rc=0 |
| （无参数） | rc=0 | rc=0 |

**ctest**：digest + pubkey 相关 **38/38 通过**。

## 六、自测与变异：一个"冗余变异"的教训

自测（`.opencode/tmp/sp255_selftest.py`）：
1. 源码含守卫（快速tripwire）；
2. **二进制行为**（权威）：4 个非法输入全部 rc=2 且点名参数、不崩溃；
3. 变异副本施加于真实文本。

| 变异 | 结果 |
|---|---|
| A：删除 `end == argv[i]` | 首轮**看似 KILLED**（被源码断言抓住），但**行为未变**——`*end != '\0'` 才是拦住 `65536x` 的那一项 |
| A'：删除 `*end != '\0'` | **KILLED by 行为断言**：`65536x` 静默按 65536 运行 |
| B：删除 `argv[i][0] == '-'` | **KILLED**（源码断言） |

**教训（续 SP251/SP252）**：变异被**源码文本断言**抓住时，必须**再验证行为是否真的回归**——
若行为未变，变异是**冗余**的，必须改锚点到**真正承载行为**的那一项。
本轮 A → A' 的修正正是如此。

## 未验证

- `bench/bench_digests.c:261` 解析机器生成文件的 `len`，未纳入（非用户输入）。
- `bench_common.c` 的 `--reps`/`--warmup-ms`（行 628/633/638）用 `NULL` end，
  但那是**内部 bench 框架**的参数解析，本轮未测其非法值行为。
- 其他 benchmark（`bench_x86`、`bench_pq_*`、`bench_modes` 等）**未用** `strtoul`
  解析 argv（扫描显示无命中），但未逐个实测。
