# SP290 — `check-doc-macro-values.py` 的多行宏值截断缺陷

## 背景

SP289 收尾候选：`check-doc-macro-usage.py` 的 `all_text()` 扫描范围 +
`check-doc-macro-values.py` 的宏值解析。

## 一、排查结论

- **`check-doc-macro-usage.py`**：`all_text()` 漏扫 `examples/`——**潜在缺陷**
  （当前无害，`examples/` 未引用任何公共宏）；
- **`check-doc-macro-values.py`**：`header_defines()` 的 `[^\n]+` **不合并
  续行** → `AEAD_VERSION_NUMBER`（值跨两行）只捕获 `\` → **真实缺陷**。

## 二、缺陷

`AEAD_VERSION_NUMBER` 定义为：
```c
#define AEAD_VERSION_NUMBER \
    AEAD_VERSION_MAKE(AEAD_VERSION_MAJOR, AEAD_VERSION_MINOR, AEAD_VERSION_PATCH)
```
`header_defines()` 捕获的值是 `\`（截断），而非完整表达式。若文档内联该
宏，比较对象是 `\` → **误报不匹配**。

**当前无害**（无文档内联 `AEAD_VERSION_NUMBER`），但**结构性缺陷**。

## 三、修法

新增 `join_continuations(txt)`（`\\\n[ \t]*` → ` `），应用于：
- `header_defines()` 的头文件文本；
- 文档块值的解析。

真树效果：`AEAD_VERSION_NUMBER` 现捕获完整值
`AEAD_VERSION_MAKE(...)`；门禁 PASS。

## 四、自测与变异

自测（`.opencode/tmp/sp290_selftest.sh`）三项：真树 PASS（142 个）/
多行值内联 PASS / 多行值错误 FAIL。

| 变异 | 结果 |
|---|---|
| A：头文件值不合并（旧缺陷） | **KILLED** |
| B：文档值不合并 | **KILLED** |
| 还原后 | selftest rc=0 |

## 五、C0

本轮**无 C 代码改动**（Python 门禁）；编译门不适用。
`check-doc-macro-values.py` 真树 PASS；17 个门禁全部 PASS。

## 六、未验证

- 未验证 `join_continuations` 对**字符串内续行**的处理（C 宏续行仅在
  行尾 `\`，字符串内 `\` 是转义；真树无此形态）；
- 未验证 `examples/` 漏扫的实际影响（当前 0 个宏引用）。
