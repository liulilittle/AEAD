# SP341 — 扫描 `if cmd; then ... fi; rc=$?` 同型缺陷

## 背景

SP340 修复 `build-all.sh` 的 `run_stage` rc 捕获缺陷后，扫描其他脚本的同型
缺陷。

## 一、排查结论

- **扫描范围**：`scripts/**/*.sh` 中所有 `rc=$?`/`cand_rc=$?`/`red_rc=$?`/
  `green_rc=$?`（共 20 处）；
- **上下文审查**：全部 20 处 `rc=$?` **紧跟命令**（无 `if`/`fi`/`local` 间隔）
  → **正确**；
- **`perf-floor-gate.sh:776`**：`rc=$?` 在 `if [ "$VERBOSE" -eq 1 ]; then`
  分支内，捕获的是 `run_ctest_preserving` 的状态（**正确**）；
- **结论**：**无同型缺陷**。

## 二、C0

构建零错误零警告；ctest rc=0。

## 三、未验证

- 未验证 `rc=$?` 在**管道**（`cmd | tee`）后的语义（`PIPESTATUS`）；
- 未验证 `local rc=$?` 的其它变体（D-494 已扫）。
