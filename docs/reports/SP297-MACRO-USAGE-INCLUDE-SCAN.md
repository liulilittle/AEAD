# SP297 — `check-doc-macro-usage.py` 漏扫 `include/aead/`

## 背景

SP296 收尾候选：`check-doc-api-comments.py` 的 `decl_lines` 与条件编译
交互（SP284 已修，无新缺陷）+ `check-doc-macro-usage.py` 的 `all_text()`
是否扫 `include/aead/`。

## 一、排查结论

`all_text()` 扫 `src/tests/bench/examples/docs/scripts`——**不扫
`include/aead/`**（除各宏自身头文件跳过外）→ **真实缺陷**（潜在）。

## 二、缺陷

一个**仅在另一个公共头文件中使用**的宏会被误报为"未使用"。
（正确语义：在**其他**公共头文件中使用 = 已使用。）

**当前无害**（真树 0 个"仅在另一个公共头文件使用"的宏），但**结构性
缺陷**。

## 三、修法

`all_text()` 的扫描根增加 `include/aead`（各宏自身头文件仍由调用方按
basename 跳过）。

真树仍 PASS（10 个未使用宏全白名单）。

## 四、自测与变异

自测（`.opencode/tmp/sp297_selftest.sh`）三项：真树 PASS（10 个）/
仅在另一公共头文件使用的宏**不**被报告 / 无处使用的宏被报告。

| 变异 | 结果 |
|---|---|
| A：不扫 `include/aead/`（旧缺陷） | **KILLED** |
| 还原后 | selftest rc=0 |

## 五、C0

本轮**无 C 代码改动**（Python 门禁）；编译门不适用。
`check-doc-macro-usage.py` 真树 PASS；17 个门禁全部 PASS。

## 六、未验证

- 未验证 `include/aead/` 之外的公共头（如 `include/aead.h` 顶层头）
  是否也需要扫描（当前 `include/aead.h` 若存在且引用宏，也会被漏检）；
- 未验证夹具中"仅在另一头文件使用"的语义是否与真实调用方一致。
