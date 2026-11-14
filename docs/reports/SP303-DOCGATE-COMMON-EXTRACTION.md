# SP303 — `documented_files()` 重复知识提取为共享模块

## 背景

SP302 收尾候选：门禁脚本间的**重复函数**（`strip_comments`/`code_blocks`/
`fences`/`all_text` 在多个脚本中重复定义，违反 C4-C6）。

## 一、排查结论

全量扫描 `scripts/*.py` 的顶层函数定义，发现：

- `documented_files()`：在 **3 个脚本**中**逐字相同**（hash `cdf122e2`）
  → `check-doc-args.py`、`check-doc-commands.py`、`check-doc-values.py`；
- `strip_comments()`：4 个变体，其中 2 个语义不同（`#` 注释 vs `/* */`
  注释）→ **非重复知识**，不提取；
- `documented_invocations()`：2 个变体（args 检查标志、values 检查值）→
  **语义不同**，不提取；
- `all_text()`：2 个变体（扫描范围不同）→ **语义不同**，不提取。

## 二、缺陷

**重复知识**：`documented_files()` 在 3 个脚本中逐字复制。新增扫描根
（如 `docs/build/`）需改 3 处，漏改即产生 SP298 同族的扫描盲区
（`check-doc-values.py` 正是因本地副本漏改而漏扫 `docs/build/`）。

## 三、修法

新增 `scripts/docgate_common.py`，内含唯一的 `documented_files()`；三个
门禁改为 `from docgate_common import documented_files`。单一事实源。

## 四、自测与变异

自测（`.opencode/tmp/sp303_selftest.sh`）三项：三个门禁真树 PASS / 三个
门禁**使用同一函数对象**（身份检查）/ 变异共享函数（移除 `docs/build/`）
后文件数下降。

| 变异 | 结果 |
|---|---|
| A：`check-doc-args.py` 改回本地副本（旧重复知识） | **KILLED** |
| 还原后 | selftest rc=0 |

## 五、C0

本轮**无 C 代码改动**（Python 门禁）；编译门不适用。
三个门禁真树 PASS；17 个门禁全部 PASS。

## 六、未验证

- 未验证 `docgate_common.py` 的 `ROOT` 与各门禁的 `ROOT` 是否一致
  （当前均为 `/mnt/f/AEAD`）；
- 未验证其他重复函数（`blocks` 在 3 个脚本中）是否语义相同（可能类似）。
