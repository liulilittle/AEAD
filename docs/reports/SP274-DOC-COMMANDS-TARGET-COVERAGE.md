# SP274 — `check-doc-commands.py` 的 `--target` 静默跳过

## 背景

SP273 收尾候选：`check-doc-commands.py` 的 `known_targets()` 在
`build/wsl-release-native/build.ninja` 不存在时返回**空集**，调用方用
`if targets and tg not in targets` 判断——空集使条件恒假，`--target`
检查被**静默跳过**（rc=0）。与 D-540（空集通过）同型。

## 一、缺陷确认

探针（`.opencode/tmp/sp274_probe.py`）构造夹具树：

| 夹具 | 结果 |
|---|---|
| 无 `build.ninja` | **rc=0，PASS**（`--target` 检查被跳过） |
| 有 `build.ninja`，target 缺失 | rc=1，正确 FAIL |
| 有 `build.ninja`，target 存在 | rc=0 |

**根因**：`known_targets()` 返回空集 + 调用方 `if targets and ...` 的
真值检查——"没有树"与"没有文档 target"不可区分。

## 二、修法

`known_targets()` 改为返回 `(names, found)`：`found=False` 表示树未配置。
调用方在 `found=False` 时**FAIL**（而不是跳过），并点名缺失的树：

```
FAIL README.md: --target bench_digest not checked: build tree
     build/wsl-release-native is not configured
```

**真树**（树已配置）仍 PASS；**夹具**（树缺失）现在 FAIL。

## 三、自测与变异

自测（`.opencode/tmp/sp274_selftest.sh`）四项：真树 PASS / 无树 FAIL /
有树 target 缺失 FAIL / 有树 target 存在 PASS。

**一处自测缺陷（关键）**：初版自测断言 `not checked: build tree` 前缀
→ 变异 B（消息去掉具体树名）**SURVIVED**。收紧为完整路径
`not checked: build tree build/wsl-release-native is not configured` 后
**2/2 KILLED**。

| 变异 | 结果 |
|---|---|
| A：恢复静默跳过 | **KILLED**（无树用例不再 PASS） |
| B：消息不再点名树 | **KILLED**（完整路径断言捕获） |
| 还原后 | selftest rc=0 |

## 四、C0

本轮**无 C 代码改动**（Python 门禁），编译门不适用。
`check-doc-commands.py` 真树 PASS；17 个门禁全部 PASS。

## 未验证

- 未验证 `build-all.sh` 第 14 阶段运行时树**必然**存在（第 1 阶段
  `gcc release native` 先于第 14 阶段，但 `--quick` 跳过第 1 阶段时
  树可能缺失 → 门禁会 FAIL，这是**期望行为**，非缺陷）；
- 未测 `build/wsl-release-native` 存在但 `build.ninja` 缺失（部分配置）
  的场景——`os.path.isfile` 同样返回 `found=False`，行为一致。
