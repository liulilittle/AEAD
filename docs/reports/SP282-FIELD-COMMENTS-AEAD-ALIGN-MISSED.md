# SP282 — `check-doc-field-comments.py` 的 `AEAD_ALIGN` 字段漏检

## 背景

SP281 收尾候选：`check-doc-structs.py` / `typedefs.py` 的不对称检查**正确**
（无 SP281 同型缺陷）。转向 `check-doc-field-comments.py` 的 `FIELD` 正则
漏检。

## 一、盲区确认

`FIELD` 正则 `^[ \t]*(?P<type>...)` 要求字段**直接以类型开头**——
但真树有 **19 个字段**是 `AEAD_ALIGN(...) uint8_t opaque[...]` 形式
（对齐宏前缀）。这些字段：
- **从未被 `FIELD` 识别** → 注释检查漏检；
- **从未被 `gaps` 报告** → 未注释字段静默跳过。

探针（`.opencode/tmp/sp282_field2.py`）：旧正则 **19 漏检**，新正则 **0 漏检**。

## 二、修法

`FIELD` 正则新增可选前缀 `(?:AEAD_ALIGN\([^)]*\)\s*)?`。

真树效果：`fields: 208 → 227`（+19），`documented structs: 36 → 55`（+19）。

## 三、自测与变异

自测（`.opencode/tmp/sp282_selftest.sh`）四项：真树 PASS / `AEAD_ALIGN`
字段带注释被识别 / `AEAD_ALIGN` 字段无注释被报告 / `AEAD_ALIGN` 字段后
detached 注释 FAIL。

**一处自测缺陷**：初版第 3 项断言 `1/1 commented; missing: opaque` 被
`tail -1` 截断 → 改为 `grep 'missing: opaque'`。

| 变异 | 结果 |
|---|---|
| A：`AEAD_ALIGN` 前缀不被识别（旧行为） | **KILLED** |
| B：`gaps` 报告不再列出未注释字段 | **KILLED** |
| 还原后 | selftest rc=0 |

## 四、C0

本轮**无 C 代码改动**（Python 门禁），编译门不适用。
`check-doc-field-comments.py` 真树 PASS；17 个门禁全部 PASS。

## 未验证

- 未测其他对齐宏前缀（如 `AEAD_PACKED`、`ALIGNAS`）；
- 未测嵌套 `AEAD_ALIGN(AEAD_ALIGN(...))`（当前 `\([^)]*\)` 只支持单层）；
- 未测 `check-doc-structs.py` 的 `fields_of()` 是否有同型漏检
  （它按 `;` 分割，不依赖 `FIELD` 正则——已验证正确）。
