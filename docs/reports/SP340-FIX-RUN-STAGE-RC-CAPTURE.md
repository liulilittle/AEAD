# SP340 — 修复 `build-all.sh` 的 `run_stage` rc 捕获缺陷

## 背景

SP339 收尾候选——审查 `build-all.sh` 的 `run_stage` 实现。

## 一、缺陷

`run_stage` 用 `if "$@"; then ... fi` 后 `rc=$?` 捕获状态：

```bash
if "$@"; then
    ...OK...
    return 0
fi
rc=$?          # <-- $? 是 if 语句的状态（恒 0），不是命令的状态
```

**后果**：失败阶段报告 `rc=0` 且 `exit 0`——**失败构建看起来是绿的**。

## 二、修复

`scripts/build-all.sh:72-103`：

```bash
"$@"
rc=$?
if [ "${rc}" -eq 0 ]; then
    ...OK...
    return 0
fi
...FAILED (rc=${rc})...
```

状态在**任何其它命令之前**捕获。

## 三、验证

- **A/B 测试**：buggy 形式 `exit-7` → `FAILED (rc=0)`（退出 0）；fixed 形式
  → `FAILED (rc=7)`（退出 7）；
- **语法**：`bash -n` OK；
- **`--help`**：rc=0；
- **C0**：构建零错误零警告。

## 四、未验证

- 未验证 `build-all.sh` 的完整运行（耗时，且会重写 `LastTest.log`）；
- 未验证 `--keep-going` 模式。
