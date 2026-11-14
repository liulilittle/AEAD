# SP293 — `check-doc-pair-consistency.py` 的 `#` 注释剥离与 `docs/guide/` 漏扫

## 背景

SP292 收尾候选：`check-doc-values.py` 的枚举解析边界 +
`check-doc-pair-consistency.py` 的 `differing` 验证边界。

## 一、排查结论

- **`check-doc-values.py`**：`value_validations()` 覆盖 29 个值标志，与
  Usage 声明**无缺口**（0 个）；invocation 前缀全为 `bash`——**无缺陷**；
- **`check-doc-pair-consistency.py`**：**两处真实缺陷**：
  1. `code_only()` 只剥离 `/* */`、`//`、`*` 行——**不剥离 `#` 注释**
     （CMake/shell 块）→ `# C++ (pulls in aead)` vs `# C++（自动带 aead）`
     被视为**代码差异**；
  2. `dirs` 只扫 `docs/api` 与 `docs`——**漏扫 `docs/guide/`**（6 对 en/zh）
     → `docs/guide/quickstart` 的差异**从未被检测**。

## 二、修法

1. `code_only()` 新增 `#` 注释剥离（`(^|\s)#[^\n]*$` → `''`，仅行首或
   空白后的 `#`，避免误伤字符串内 `#`）；
2. `dirs` 增加 `docs/guide`。

真树效果：`35 → 41` 对；6 对 guide 文档 0 差异；门禁 PASS。

## 三、自测与变异

自测（`.opencode/tmp/sp293_selftest.sh`）四项：真树 PASS（41 对）/
guide `#` 注释差异 PASS / guide 代码差异 FAIL / api `#` 注释差异 PASS。

| 变异 | 结果 |
|---|---|
| A：不剥离 `#`（旧缺陷） | **KILLED** |
| B：漏扫 `docs/guide/`（旧缺陷） | **KILLED** |
| 还原后 | selftest rc=0 |

## 四、C0

本轮**无 C 代码改动**（Python 门禁）；编译门不适用。
`check-doc-pair-consistency.py` 真树 PASS；17 个门禁全部 PASS。

## 五、未验证

- 未验证 `#` 剥离对**字符串内 `#`** 的处理（如 `set(X "#")`——真树无此
  形态，但正则 `(^|\s)#` 会误伤）；
- 未验证 `docs/guide/` 之外的子目录（`docs/build`、`docs/snippets`、
  `docs/superpowers`）是否有 en/zh 对。
