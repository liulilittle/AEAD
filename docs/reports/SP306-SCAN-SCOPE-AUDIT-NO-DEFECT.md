# SP306 — 门禁扫描范围与 `ROOT` 常量一致性排查（无缺陷）

## 背景

SP305 收尾候选：`blocks()` 对未闭合围栏的行为（延伸到 EOF）是否应改为报错；
`strip_comments` 的 4 个变体统一。

## 一、排查结论

- **`blocks()` 未闭合围栏行为**：`blocks()` 是**纯提取器**（无报错能力），
  未闭合围栏延伸 EOF 不会静默通过门禁（块体仍被检查）→ **无缺陷**；
- **`ROOT` 常量一致性**：18 个脚本全部为 `/mnt/f/AEAD` → **无缺陷**；
- **`check-doc-api-comments.py` / `check-doc-field-comments.py`**：
  `DOCS = docs/api`（只扫 API 页，正确）→ **无缺陷**；
- **`check-doc-enum-comments.py`**：只扫 `HDR`（不依赖 docs）→ **无缺陷**；
- **`check-internal-comments.py` / `check-macro-shifts.py`**：扫描范围
  `SRC`/`HDR`（正确）→ **无缺陷**。

## 二、结论

本轮排查**未发现新缺陷**。门禁脚本的扫描范围与常量已在前序轮次
（SP298–SP305）系统性修复，剩余候选均为**语义不同**的合理实现。

## 三、C0

本轮**无代码改动**；17 个门禁全部 PASS。

## 四、未验证

- 未验证 `strip_comments` 的 4 个变体是否应统一（2 个语义不同：`#` 注释
  vs `/* */` 注释，强制统一会破坏语义）；
- 未验证 `blocks()` 对未闭合围栏的「延伸到 EOF」行为是否应改为报错
  （真树 0 个未闭合围栏）。
