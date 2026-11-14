# SP304 — `blocks()` 重复知识提取为共享模块

## 背景

SP303 收尾候选：`blocks`（3 个脚本）是否语义相同（重复知识）。

## 一、排查结论

`blocks()` 在 **3 个脚本**中**逐字相同**（hash `940902f1`）：
`check-doc-enums.py`、`check-doc-structs.py`、`check-doc-typedefs.py`。

## 二、缺陷

**重复知识**：`blocks()` 在 3 个脚本中逐字复制。新增围栏类型（如 `~~~`）
或调整正则需改 3 处，漏改即产生扫描盲区。违反 C4-C6。

## 三、修法

`scripts/docgate_common.py` 新增 `blocks()`；三个门禁改为
`from docgate_common import blocks`。单一事实源。

## 四、自测与变异

自测（`.opencode/tmp/sp304_selftest.sh`）三项：三个门禁真树 PASS / 三个
门禁**使用同一函数对象**（身份检查）/ 变异共享 `blocks()` 正则后提取数
归零。

| 变异 | 结果 |
|---|---|
| A：`check-doc-enums.py` 改回本地副本（旧重复知识） | **KILLED** |
| 还原后 | selftest rc=0 |

## 五、C0

本轮**无 C 代码改动**（Python 门禁）；编译门不适用。
三个门禁真树 PASS；17 个门禁全部 PASS。

## 六、未验证

- 未验证 `blocks()` 的正则 ```` ```[a-zA-Z]*\n ```` 是否覆盖 `~~~` 围栏
  （真树仅用 ```）；
- 未验证 `docgate_common.py` 的 `blocks()` 与 `check-doc-signatures.py` 的
  `code_blocks()` 是否语义相同（后者支持 `~~~`，可能应统一）。
