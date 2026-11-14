# SP273 — 文档/代码一致性门禁接入构建流程

## 背景

SP272 收尾候选：17 个文档/代码一致性门禁**从未在构建流程中执行过**——它们
只被手工调用。一个文档 API 漂移、头文件自包含性回归、头文件/注释不匹配
都能通过树里每一个 ctest 而不被发现。

## 一、清点

- `scripts/check-*.py`：**19** 个；`scripts/check-*.sh`：**6** 个。
- 其中 **17** 个是文档/代码一致性门禁（API/struct/enum/typedef 注释、
  en/zh 配对一致性、文档命令/参数/值、宏值/用法、内部注释、宏移位、
  头文件自包含性）。
- 接入状态：**0/17** 在 `build-all.sh` 中注册（仅 `check-tree-coverage.sh`
  作为第 13 阶段注册）。

## 二、新聚合脚本

`scripts/check-doc-gates.sh`：按顺序运行 17 个门禁；**任一失败 → 聚合
`exit 1`**（`build-all.sh` 的 `run_stage` 把非零退出变成 FAILED 阶段）。

`build-all.sh` 新增**第 14 阶段**：
```
run_stage "documentation/code gates" ./scripts/check-doc-gates.sh
```

结果：**`RESULT: PASS -- all 17 documentation/code gates passed`**。

## 三、SP272 回归修正

`check-header-self-containment.sh` 残留 `cd "$(dirname "$0")/.."`——
自测在夹具目录运行时门禁**始终审计真树**（33 个），夹具从未被测。
SP272 报告"PASS"基于真树（真树本就通过），**夹具从未参与**。

**修法**：删除 `cd` 行，保留 `ROOT="${1:-$(pwd)}"` 覆盖。

## 四、自测与变异

自测（`.opencode/tmp/sp273_selftest.sh`）断言四项：
1. `build-all.sh` 注册聚合阶段；
2. 聚合在真树 PASS；
3. **注入失败门禁 → 聚合 rc=1**（失败传播）；
4. **从聚合列表删除门禁 → 该门禁不再运行**（列表覆盖）。

**一处自测缺陷（关键）**：初版自测只**打印**聚合输出、不检查退出码
→ 变异 A（删注册）/B（删门禁）/C（聚合恒 `exit 0`）**全部 SURVIVED**。
改为断言四项后 **3/3 KILLED**。

**一处变异缺陷**：变异 C 初版用 `if false; then` 只抑制打印、`exit 1`
仍在块内 → 不是有效变异；改为替换整个失败分支为 `exit 0` 后才真正
破坏退出路径。

## 五、C0

本轮**无 C 代码改动**（新增 shell 脚本 + 注册），编译门不适用。
`bash -n scripts/build-all.sh` rc=0；17 个门禁全部 PASS。

## 未验证

- 未在 `--quick` 模式下端到端跑 `build-all.sh`（耗时过长）；
- 未验证聚合阶段在 `build-all.sh` 失败时是否被 `--keep-going` 正确跳过；
- `check-doc-commands.py` 依赖 `build/wsl-release-native/build.ninja`
  的 target 名——若该树未配置，`known_targets()` 返回空集，
  `--target` 检查被**静默跳过**（既有行为，非本轮引入）。
