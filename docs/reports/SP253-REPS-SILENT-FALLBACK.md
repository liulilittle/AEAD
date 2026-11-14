# SP253 — `--reps` 静默兜底：值非法却打印虚假标签

## 背景

SP252 收尾候选：给 `check-cxx-overhead.sh --reps` 加同样的快速失败守卫并实测。

## 一、发现：比 `--jobs` 更糟——**静默**错误值

`--reps` 的值**从不校验**，原样传给 benchmark 可执行文件。
而 `tests/cxx/bench_cxx_overhead.cpp:126-128` 是：

```cpp
const int reps_i = (argc > 2) ? (int)std::strtol(argv[2], nullptr, 10) : 31;
const int reps = reps_i > 0 ? reps_i : 31;   // 静默兜底
```

`strtol("notanumber")` 返回 0 → `reps_i > 0` 为假 → **静默用 31**。
而脚本在上一行打印 `== 65536 bytes, median of notanumber`——
**标签是假的**：用户看到 "median of notanumber"，实际跑的是 31 次。

| 传入 | 实际运行 | 打印标签 | 结果 |
|---|---|---|---|
| `notanumber` | 31 reps | "median of notanumber" | **假标签** |
| `0` | 31 reps | "median of 0" | **假标签** |
| `-1` | 31 reps | "median of -1" | **假标签** |

比 SP252 的 `--jobs` **更糟**：`--jobs` 至少会**报错**（虽然晚），
`--reps` 连报错都没有——**静默**用默认值并打印虚假标签。

## 二、修法

`scripts/check-cxx-overhead.sh:32-40` 加快速失败守卫（与 `--jobs` 同构）：

```bash
case "${REPS}" in
    ''|*[!0-9]*) echo "error: --reps needs a positive integer, got '${REPS}'" >&2; exit 2 ;;
esac
[ "${REPS}" -gt 0 ] || { echo "error: --reps must be > 0, got '${REPS}'" >&2; exit 2; }
```

实测：`notanumber`/`0`/`-1`/`3.5` 全部 rc=2 且**点名 `--reps`**；
`--reps=3` 合法且**真的跑 3 次**（输出 "median of 3"、"3 paired ratios"），
证明值确实流到 benchmark。

**空值行为**：`--reps ''` 被派发器的 `${1:-9}` 替换为 9（默认），
守卫看不到空值——这是**正确**行为（空 → 默认），自测已断言。

## 三、自测：一个"测副本所以测不到"的教训

初版自测用**夹具副本**的脚本测守卫，变异（删除真实脚本的守卫）**不影响副本**，
导致变异**不可见**——自测本身通过了，却什么都没验证。
**修正**：自测改为**复制真实脚本的文本**、在副本上施加变异，
断言"真实脚本拒绝非法值 **且** 变异副本不拒绝"。

**变异 KILLED**：删除守卫后，`--reps notanumber` 不再被拒绝，
而是**先构建 benchmark**（输出 `== building bench_cxx_overhead ...`），
selftest rc=1（`illegal value 'notanumber' must be rejected`）。

## 四、守卫的位置正确性

自测额外断言：非法值被拒绝时输出里**不含 `median of`**——
证明守卫在 **benchmark 运行之前**生效，而不是事后。

## 未验证

- `--build-dir` 的值未校验（任意路径都接受；可能有意——路径不存在时
  cmake 会报错，属"晚失败"但错误信息明确）。
- benchmark 的 `size` 参数（第一个位置参数）同样用 `strtoul` + 静默兜底
  （`bench_cxx_overhead.cpp:124-125`），脚本层未校验——本轮未处理。
- `--reps` 的**上限**未设（如 `--reps 1000000000` 会跑极久），未做合理性检查。
