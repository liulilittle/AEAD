# SP305 — `code_blocks()` 统一到共享 `blocks()`（支持 `~~~` 围栏）

## 背景

SP304 收尾候选：`check-doc-signatures.py` 的 `code_blocks()` 与
`docgate_common.py` 的 `blocks()` 统一（支持 `~~~`）。

## 一、排查结论

`check-doc-signatures.py` 的 `code_blocks()` 支持 ```` ``` ````+`~~~` 两种
围栏，而 `docgate_common.py` 的 `blocks()` 仅支持 ```` ``` ````。两者
**语义不同**（围栏支持范围），但都是「提取围栏块体」的同一概念。

## 二、缺陷

**同一概念的两种实现**：`code_blocks()` 支持 `~~~`，`blocks()` 不支持。
新增围栏类型需改两处；漏改即产生扫描盲区。违反 C4-C6。

## 三、修法

`docgate_common.py` 的 `blocks()` 升级为支持 ```` ``` ````+`~~~`（采用
`code_blocks()` 的实现，返回 generator）；`check-doc-signatures.py` 改为
`from docgate_common import blocks as code_blocks`。

真树效果：`blocks()` 现支持 `~~~`；0 个未闭合围栏（真树无影响）。

## 四、自测与变异

自测（`.opencode/tmp/sp305_selftest.sh`）两项：四个门禁真树 PASS /
`blocks()` 支持 ```` ``` ```` 与 `~~~` + `check-doc-signatures.py` 使用
共享函数。

| 变异 | 结果 |
|---|---|
| A：回退 `blocks()` 为旧 list-based ```` ``` ````-only（旧缺陷） | **KILLED** |
| 还原后 | selftest rc=0 |

## 五、C0

本轮**无 C 代码改动**（Python 门禁）；编译门不适用。
四个门禁真树 PASS；17 个门禁全部 PASS。

## 六、未验证

- 未验证 `blocks()` 从 list 改为 generator 是否影响其他调用点
  （当前 4 个门禁均用迭代，兼容）；
- 未验证 `blocks()` 对未闭合围栏的「延伸到 EOF」行为是否应改为报错
  （真树 0 个未闭合围栏）。
