# SP281 — `check-doc-enums.py` 的 DEFERRED 白名单盲区与不对称检查跳过

## 背景

SP280 收尾候选：`check-doc-enums.py` 的 `DEFERRED` 白名单（同 D-582 未验证）
与 `se != sz` 检查的**结构性缺陷**。

## 一、盲区确认

探针（`.opencode/tmp/sp281_probe.py`）三项：

| # | 场景 | 旧行为 |
|---|---|---|
| 1 | DEFERRED 对真实延迟枚举（en 有 zh 无） | PASS（正确） |
| 2 | DEFERRED 对**已一致**的枚举 | **PASS**（盲区：白名单未验证） |
| 3 | DEFERRED 对**未定义**枚举 | FAIL（`asymmetric`） |

## 二、修法（两处）

1. **DEFERRED 验证**：`se == sz` 且 `deferred_here` 非空 → FAIL
   （`do not correspond to an en/zh asymmetry`）。
2. **结构性缺陷（关键）**：原代码 `if se != sz:` 内定义 `drop()`，
   但**无 DEFERRED 时整个不对称检查被跳过**——`se != sz` 的检查
   原本在 `if se != sz:` 内，但本轮重构时发现 `drop()` 定义在
   `if deferred_here:` 内，导致**无 DEFERRED 时不检查不对称**。
   修正：`drop()` 无条件定义，`se == sz` / `se != sz` 两分支独立。

## 三、自测与变异

自测（`.opencode/tmp/sp281_selftest.sh`）五项：真树 PASS / DEFERRED 真实
PASS / DEFERRED 已一致 FAIL / DEFERRED 未定义 FAIL / 无 DEFERRED 真实不对称 FAIL。

**一处自测缺陷（关键）**：初版第 5 项（无 DEFERRED 真实不对称）**PASS**——
因为原代码 `if deferred_here:` 包裹整个不对称检查，无 DEFERRED 时
**完全不检查**。这是**真实的门禁缺陷**，由自测第 5 项暴露。

| 变异 | 结果 |
|---|---|
| A：DEFERRED 验证禁用（旧行为） | **KILLED** |
| B：无 DEFERRED 时不对称检查跳过（结构缺陷） | **KILLED** |
| 还原后 | selftest rc=0 |

## 四、C0

本轮**无 C 代码改动**（Python 门禁），编译门不适用。
`check-doc-enums.py` 真树 PASS；17 个门禁全部 PASS。

## 未验证

- 未测 `check-doc-structs.py` 是否有同型 `DEFERRED`/不对称检查跳过；
- 未测 `check-doc-typedefs.py` 的 `se != sz` 检查（无 DEFERRED 机制，
  但需确认不对称检查不被跳过）；
- 未测 `resolve()` 返回 `None`（unparseable value）的路径。
