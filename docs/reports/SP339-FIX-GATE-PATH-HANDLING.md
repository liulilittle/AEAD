# SP339 — 修复 `check-doc-gates.sh` 的路径拼接脆弱性

## 背景

SP338 接入 3 个门禁后发现：`check-doc-gates.sh:41,43` 的 `"scripts/$g"` 对
`../tests/oracle/check_kat_coverage.sh` 生成 `scripts/../tests/...`（含冗余
`..` 组件，依赖 CWD 且脆弱）。

## 一、修复内容

1. `GATES` 数组改为**仓库根相对路径**（`scripts/...`、`tests/oracle/...`）；
2. 循环改为直接执行 `"$g"`（不再拼接 `scripts/` 前缀）。

## 二、验证

- **门禁集**：21/21 PASS；
- **CWD 无关**：从 `/tmp` 运行 `tests/oracle/check_kat_coverage.sh` rc=0
  （`cd "$(dirname "$0")/.."` 保证 CWD 为仓库根）；
- **`build-all.sh:315`**：`./scripts/check-doc-gates.sh` 调用正确；
- **C0**：构建零错误零警告。

## 三、未验证

- 未验证 `build-all.sh` 的完整运行（耗时）；
- 未验证 `check-doc-gates.sh` 的变异敏感性（SP338 已验证 3 个新增门禁）。
