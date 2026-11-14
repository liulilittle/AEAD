# SP251 — 文档参数形式自动断言：脚本用法 vs 文档调用

## 背景

SP250 收尾候选：把 `--help` 参数形式核对做成自动断言。
SP250 只查**存在性**（脚本/目录/目标），不查**参数形式**是否被脚本接受。

## 一、方法

新增 `scripts/check-doc-args.py`：

1. 从每个脚本解析 `case "$1" in ... esac` 派发器——这是"脚本接受什么"的**权威**；
2. 从 README 与 `docs/*.md` 提取每条 `bash scripts/<name>.sh <args>` 调用
   （**同一行**内，剥整行注释）；
3. 逐参数断言被派发器接受；**值标志**（`--compiler`、`--jobs`、`--build-dir`、
   `--reps`）消费的下一个 token 是**值**，不作为参数检查。

```
RESULT: PASS -- all 8 documented argument(s) accepted
NOTE README.md: scripts/check-cxx-matrix.sh has no case dispatcher;
       0 documented argument(s) accepted unverified
```

## 二、文档中的 6 种调用形式

| 脚本 | 参数 |
|---|---|
| `build-wsl.sh` | `release native` |
| `build-wsl.sh` | `release native --compiler clang` |
| `build-wsl.sh` | `release aarch64` |
| `check-cxx-matrix.sh` | （无） |
| `check-cxx-overhead.sh` | （无） |
| `check-doc-snippets.sh` | `--run` |

全部被各自脚本接受。

## 三、三个探针缺陷（都已修正）

1. **`case "$1"` 正则不匹配**：`r'case "\$1" in(.*?)\nesac'` 要求 `esac` 在行首，
   实际 `esac` 有缩进 → 全部门禁 SKIP。改 `r'case\s+"\$1"\s+in(.*?)esac'`。
2. **调用参数跨行抓取**：`(?:\s+[^\s#`]+)*` 的 `\s` 匹配换行，把下一行的
   `ctest --test-dir ...` 当成 `build-wsl.sh` 的参数 → 4 个假阳性。
   改 `[ \t]+` 限定同一行。
3. **值标志重复消费**：`--compiler clang` 的 `clang` 被当成独立参数检查。
   引入 `value_flags`（派发器分支里 `shift` 且读 `${1` 的标志）。

## 四、变异测试：一次"看似 KILLED 实则冗余"的教训

| 变异 | 首轮结果 | 修正后 |
|---|---|---|
| A：值标志不消费下一 token | **SURVIVED** | **KILLED**（`real tree must pass`） |
| B：禁用拒绝上报 | KILLED（`rejected flag must be named`） | KILLED |

**变异 A 首轮存活的原因**：门禁里还有**第二条**分支
（`elif a.startswith('--') and '=' not in a and a in disp['flags']: i += 2`）
同样消费下一个 token——变异是**冗余**的，改哪一条都不影响行为。
**修正**：删除冗余分支，让 `value_flags` 成为**唯一**权威；
同时**强化自测**，新增 `--mode fast` 夹具（`fast` 不是合法字面量，
若值标志不消费则必须报错）。

**教训**：变异存活时，先判断"变异是否真的改变了行为"——
若两条路径都能达到同一效果，变异就是冗余的，必须**删除冗余**或**强化断言**，
而不是判"变异无效"放过。

## 五、`check-cxx-matrix.sh` 的 NOTE

该脚本**没有** `case "$1"` 派发器（全文不读 `$@`），
文档调用它时**不带参数**，因此"未验证"不影响正确性。
门禁以 NOTE 形式记录这一覆盖缺口，不静默跳过。

## 未验证

- 值标志的**值**是否合法（如 `--compiler clang` 的 `clang` 是否是脚本认识的编译器）
  未检查——脚本对 `COMPILER` 的取值另有一处 `case` 校验，本门禁未解析那层。
- `--jobs N` 的 `N` 是否为正整数未检查。
- 门禁只解析 `case "$1"` 派发器；用 `getopts` 或 `[ "$1" = ...` 的脚本会落到
  "无派发器"的 NOTE 分支（当前只有 `check-cxx-matrix.sh` 一例）。
