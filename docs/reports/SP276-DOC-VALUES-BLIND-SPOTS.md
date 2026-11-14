# SP276 — `check-doc-values.py` 的两处盲区

## 背景

SP275 收尾候选：`check-doc-values.py` 的同型盲区——`${1:-}` 形式不被识别
（与 D-575 同型）、无分发器脚本静默通过（与 D-573 同型）。

## 一、两处盲区

| # | 盲区 | 探针结果 |
|---|---|---|
| 1 | `case "${1:-}" in` 不被识别（正则 `\}` 必需） | `dollarbrace.sh --mode bogus` → **未检测**（rc=0） |
| 2 | 无分发器脚本 → `value_validations` 返回空 dict → 静默通过 | `nodisp.sh --mode bogus` → **未检测**（rc=0） |

`whileloop.sh`（`while [ $# -gt 0 ]; do case "$1" in`）已正确检测。

## 二、修法

1. **盲区 1**：正则改为 `\$\{?1(?::-[^"}]*)?\}?"`（`\}` 可选）+ 支持
   `while` 循环分发器——与 SP275 的 `check-doc-args.py` 修法一致。
2. **盲区 2**：`main()` 新增前置检查——`validators` 为空且文档参数含
   `--flag` → **FAIL** 并点名脚本与参数。

## 三、自测与变异

自测（`.opencode/tmp/sp276_selftest.sh`）五项：真树 PASS / `${1:-}` 非法值
FAIL / `while` 循环非法值 FAIL / 无分发器 FAIL / 合法值 PASS。

| 变异 | 结果 |
|---|---|
| A：`${1:-}` 形式不被识别 | **KILLED** |
| B：无分发器静默通过 | **KILLED** |
| C：裸 `$1` 形式不被识别 | **KILLED** |
| 还原后 | selftest rc=0 |

## 四、C0

本轮**无 C 代码改动**（Python 门禁），编译门不适用。
`check-doc-values.py` 真树 PASS；17 个门禁全部 PASS。

## 未验证

- 未测 `--flag=value` 内联形式的非法值（探针用空格分隔形式）；
- 未测数值校验（`positive_int`）路径——真树只有 1 个文档值，覆盖薄；
- 未测 `value_validations` 的 `None` 校验器（脚本有值标志但无校验）——
  当前返回 `None` → `value_ok` 恒真，是**有意设计**（无校验不报错）。
