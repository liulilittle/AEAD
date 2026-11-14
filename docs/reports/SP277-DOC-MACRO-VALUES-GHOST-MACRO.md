# SP277 — `check-doc-macro-values.py` 的幽灵宏盲区

## 背景

SP276 收尾候选：`check-doc-macro-values.py` 的盲区——文档内联了头文件
**不存在的宏名**（幽灵宏）→ `if name not in hdr: continue` **静默跳过**
（与 D-571/D-573/D-577 同族：静默跳过）。

## 一、盲区确认

探针（`.opencode/tmp/sp277_probe.py`）构造夹具：

| 块 | 内容 | 旧行为 |
|---|---|---|
| 0 | `AEAD_GHOST`（头文件无） | **静默跳过** |
| 1 | `AEAD_FOO 8`（头文件 7） | FAIL（正确） |
| 2 | `AEAD_BAR 10`（头文件 9，`C` 大写 fence） | FAIL（正确） |
| 3 | `AEAD_FOO 99`（`~~~` fence） | FAIL（正确） |
| 4 | `AEAD_BAR 9`（正确） | PASS（正确） |

旧输出 `3 of 4`——幽灵宏未计入，`C` 大写与 `~~~` fence 均被正确识别。

## 二、修法

`name not in hdr` 时 **FAIL** 并打印 `<not defined in any public header>`，
同时计入 `checked`（否则 `failures > checked`，计数不一致）。

## 三、自测与变异

自测（`.opencode/tmp/sp277_selftest.sh`）五项：真树 PASS / 幽灵宏 FAIL /
错误值 FAIL / 正确值 PASS / `C` 大写 + `~~~` fence 均识别。

**一处自测缺陷（关键）**：初版自测断言 FAIL + 宏名 + `<not defined`，
**未断言计数** → 变异 B（幽灵宏不计入 `checked`）**SURVIVED**。收紧为
`1 of 1 inlined macro` 后 **2/2 KILLED**。

| 变异 | 结果 |
|---|---|
| A：幽灵宏静默跳过（旧行为） | **KILLED** |
| B：幽灵宏不计入 `checked` | **KILLED**（收紧计数断言后） |
| 还原后 | selftest rc=0 |

## 四、C0

本轮**无 C 代码改动**（Python 门禁），编译门不适用。
`check-doc-macro-values.py` 真树 PASS（142 宏）；17 个门禁全部 PASS。

## 未验证

- 未测多行 `#define`（带续行 `\`）——`[^\n]+` 只取首行；
- 未测头文件宏的**条件编译**（`#if` 内定义）——`header_defines()` 不区分；
- 未测文档块的 `info` 为 `cpp`/`h`/`` 的其余形式（只测了 `c`/`C`）。
