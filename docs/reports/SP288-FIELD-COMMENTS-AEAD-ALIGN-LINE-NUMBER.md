# SP288 — `check-doc-field-comments.py` 的 `AEAD_ALIGN` 跨行匹配缺陷

## 背景

SP287 收尾候选：`check-doc-field-comments.py` 的 `gaps` 上限与 SP282/SP286
的同型边界（`FIELD` 是否漏检同行多字段）。

## 一、排查结论

- **STRUCT 的 `[^}]*` 截断**：真树 0 个（枚举/结构体内无含 `}` 的注释）；
- **FIELD 漏检同行多字段**：真树 0 个（无 `int a, b;` 形态）；
- **`AEAD_ALIGN` 前缀的 `\s*` 跨行**：**真实缺陷**——`FIELD` 的
  `(?:AEAD_ALIGN\([^)]*\)\s*)?` 中 `\s*` 含 `\n`，使 match **起始于
  `AEAD_ALIGN` 行**而非字段行 → `field_comment_lines` 记录错误行号。

**当前无害**（5 个 `AEAD_ALIGN` 字段均无注释），但**结构性缺陷**：
未来给这些字段加注释会**误报 detached**。

## 二、修法

`AEAD_ALIGN\([^)]*\)\s*` → `AEAD_ALIGN\([^)]*\)[ \t]*`（**不跨行**）。

真树效果：5 个字段的 match 起始于**字段行**（`name` 在该行）；
`fields: 227`、`detached: 0`、PASS。

## 三、自测与变异

自测（`.opencode/tmp/sp288_selftest.sh`）四项：真树 PASS（`fields: 227`）/
`AEAD_ALIGN` 字段带注释无 detached / `AEAD_ALIGN` 字段无注释无 detached /
detached 注释 FAIL。

| 变异 | 结果 |
|---|---|
| A：`\s*` 跨行（旧缺陷） | **KILLED** |
| 还原后 | selftest rc=0 |

## 四、C0

本轮**无 C 代码改动**（Python 门禁）；编译门不适用。
`check-doc-field-comments.py` 真树 PASS；17 个门禁全部 PASS。

## 五、未验证

- 未验证 `FIELD` 对**同行多字段**的处理（真树 0 个，但模式本身不支持）；
- 未验证 `STRUCT` 对**含 `}` 注释**的处理（真树 0 个，模式本身会截断）。
