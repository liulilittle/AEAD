# SP252 — 值标志的值合法性断言 + `--jobs` 快速失败

## 背景

SP251 收尾候选：解析值标志的**值**合法性。
SP251 只查"参数被接受"，不查"值合法"。

## 一、发现：`--jobs` 的值从不校验

`docs/build.md:48` 把 `--jobs N` 描述为 "parallel build width"（隐含 N 是数字），
但 `scripts/build-wsl.sh` 把 `JOBS` **原样**传给 `cmake --parallel`：

```bash
if [ -n "${JOBS}" ]; then
    BUILD_ARGS=(--build "${BUILD_DIR}" --parallel "${JOBS}")
```

实测 `bash scripts/build-wsl.sh release native --jobs notanumber`：
**先完整 configure（0.9s + 生成），再在 cmake 内部失败**，
错误信息是 cmake 的 usage，**不提 `--jobs`**——用户看到的是
"cmake 不认识 --parallel 的参数"，而不是"你传了非法的 --jobs"。

**修法**（`scripts/build-wsl.sh:65-72`）：加快速失败守卫。

```bash
if [ -n "${JOBS}" ]; then
    case "${JOBS}" in
        ''|*[!0-9]*) echo "error: --jobs needs a positive integer, got '${JOBS}'" >&2; exit 2 ;;
    esac
    [ "${JOBS}" -gt 0 ] || { echo "error: --jobs must be > 0, got '${JOBS}'" >&2; exit 2; }
fi
```

实测：`--jobs notanumber` → rc=2 且**点名 `--jobs`**；`--jobs 0` → rc=2；
`--jobs 16` → 正常进入 configure/build。

## 二、值合法性门禁

新增 `scripts/check-doc-values.py`：

1. 复用 SP251 的"哪些标志消费值"判定（派发器分支 `shift` 且读 `${1`）；
2. 解析每个值变量的**校验**：
   - 第二个 `case "$VAR" in ... esac` → 枚举合法值；
   - 数值守卫（`-eq`/`-le`/`-ge`/正则 `[0-9]+`）→ 正整数；
   - 都没有 → 不校验（记为 None）；
3. 检查文档中每个值（`--flag value` 与 `--flag=value` 两种形式）。

```
RESULT: PASS -- all 1 documented value(s) legal
```

当前文档只有 1 个值（`--compiler clang`），合法。

## 三、两个探针缺陷

1. **内联形式漏检**：`a in validators` 用整 token 查表，
   而 `--compiler=bogus` 不等于 `--compiler` → 内联值从未被检查。
   改为先 `a.split('=', 1)[0]` 再查表。
2. **自测断言误匹配**：`'clang' not in out` 会匹配**错误信息里的合法值列表**
   （`['clang', 'gcc']`）。改为只检查 `FAIL` 行，并断言**行数**。

## 四、变异测试

| 变异 | 首轮 | 修正后 |
|---|---|---|
| A：枚举校验被忽略 | KILLED | KILLED |
| B：内联 `--flag=value` 不检查 | **SURVIVED** | **KILLED** |

**变异 B 首轮存活**：夹具的内联值是 `--compiler=gcc`（**合法**），
跳过内联检查不产生任何失败。
**修正**：夹具改为 `--compiler=bogus`（**非法**内联值），
变异 B 立即暴露——**自测夹具必须包含"只有目标路径才能发现"的输入**
（同 SP251 变异 A 的教训）。

## 五、`--jobs` 守卫与门禁的关系

门禁当前**不检查** `--jobs` 的值（因为文档没有 `--jobs N` 的**命令实例**，
只有 `docs/build.md:48` 的表格条目）。
`--jobs` 守卫是**脚本层**的加固，不是文档门禁的一部分——
两者互补：门禁查"文档写的值是否合法"，守卫查"任何调用者传的值是否合法"。

## 未验证

- `--reps`（`check-cxx-overhead.sh`）同样**不校验**值，
  `--reps notanumber` 会被传给 benchmark 可执行文件，行为未知——未实测。
- `--build-dir` 的值未校验（任意路径都接受，可能是有意的）。
- 门禁的"正整数"判定依赖正则/算术守卫的**存在**，
  若脚本用其他方式校验（如 `[[ $V =~ ^[0-9]+$ ]]`），可能漏判。
