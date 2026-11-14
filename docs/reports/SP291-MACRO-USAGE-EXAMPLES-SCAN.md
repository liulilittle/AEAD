# SP291 — `check-doc-macro-usage.py` 漏扫 `examples/`（D-608 修复）

## 背景

SP290 收尾候选：修 D-608（`all_text()` 漏扫 `examples/`）+ 排查
`check-doc-structs.py` 的多行结构体边界。

## 一、排查结论

- **`check-doc-structs.py`**：`HDR_STRUCT` 截断（0 个）、`blocks()` 同行
  内容（0 个）、嵌套结构体（0 个）——**无缺陷**；
- **`check-doc-macro-usage.py`**：`all_text()` 的 `SOURCE_DIRS` 未含
  `examples/` → **真实缺陷**（D-608）。

## 二、缺陷

`all_text()` 扫 `src/tests/bench/docs/scripts`，**漏扫 `examples/`** →
一个仅在 `examples/` 使用的公共宏会被误报为"未使用"。

**当前无害**（`examples/` 引用 0 个公共宏），但**结构性缺陷**。

## 三、修法

`SOURCE_DIRS = ['src', 'tests', 'bench']` → `['src', 'tests', 'bench', 'examples']`。

真树仍 PASS（10 个未使用宏全部白名单）。

## 四、自测与变异

自测（`.opencode/tmp/sp291_selftest.sh`）三项：真树 PASS（10 个）/
仅 `examples/` 使用的宏**不**被报告 / 无处使用的宏被报告。

| 变异 | 结果 |
|---|---|
| A：`examples/` 不扫描（旧缺陷） | **KILLED** |
| 还原后 | selftest rc=0 |

## 五、C0

本轮**无 C 代码改动**（Python 门禁）；编译门不适用。
`check-doc-macro-usage.py` 真树 PASS；17 个门禁全部 PASS。

## 六、未验证

- 未验证 `examples/` 中未来的宏引用（当前 0 个）；
- 未验证 `check-doc-structs.py` 的 `fields_of` 对含 `;` 注释的处理
  （`strip_comments` 先于分割，真树无此形态）。
