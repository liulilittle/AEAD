# SP307 — `doc_snippets` CTest 注册与 snippet 引用排查（无缺陷）

## 背景

SP306 收尾候选：`check-doc-snippets.sh` 的 `doc_snippets` CTest 注册是否
覆盖 `docs/guide/` 中的 snippet 引用。

## 一、排查结论

- **snippet 引用**：`docs/guide/` 引用 8 个 snippet 文件，全部存在于
  `docs/snippets/`（9 个）→ **无缺失**；
- **`doc_snippets` CTest 注册**：`add_test(doc_snippets ... --run)` +
  `PASS_REGULAR_EXPRESSION "run=[1-9][0-9]*"`（要求至少运行 1 个 snippet）
  → **无缺陷**；
- **`check-doc-snippets.sh` glob**：`docs/snippets/snippet_*` 覆盖全部
  9 个 snippet（含 `snippet_cpp_throw.cpp`）→ **无缺陷**。

## 二、结论

本轮排查**未发现新缺陷**。`doc_snippets` 已正确注册 `--run` 与
`PASS_REGULAR_EXPRESSION`，snippet 引用全部可解析。

## 三、C0

本轮**无代码改动**；17 个门禁全部 PASS。

## 四、未验证

- 未验证 `snippet_cpp_throw.cpp` 是否被任何文档引用（真树引用 8/9，
  `snippet_cpp_throw.cpp` 未被引用——但它是 `-fno-exceptions` 例外演示，
  可能有意不引用）；
- 未验证 `docs/snippets/` 中未被引用的是否应删除（孤儿 snippet）。
