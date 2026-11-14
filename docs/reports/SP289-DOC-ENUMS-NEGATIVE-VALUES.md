# SP289 — `check-doc-enums.py` 的负值枚举崩溃缺陷

## 背景

SP288 收尾候选：`check-doc-typedefs.py` 的多行 typedef 匹配（无缺陷）+
`check-doc-enums.py` 的 `DEFERRED` 与多行枚举。

## 一、排查结论

- **`check-doc-typedefs.py`**：`TYPEDEF` 不匹配注释内伪 typedef（0 个）、
  `blocks()` 无同行内容（0 个）、17 个头文件 typedef 全部真实——**无缺陷**；
- **`check-doc-enums.py`**：`ENUM` 的 `[^}]*` 截断（0 个）、非数值成员值
  （0 个）——但 `resolve()` 的 `^(\d+)$` **拒绝负值** → **真实缺陷**。

## 二、缺陷

`aead_status` 有 19 个负值成员（`-1`..`-19`）→ `resolve()` 返回 `None`
→ 门禁存储 `hdr['aead_status'] = None`。若文档内联 `aead_status`，
`set(got) != set(want)` 中 `set(None)` 抛 **TypeError 崩溃**。

**当前无害**（无文档内联 `aead_status`），但**结构性缺陷**。

## 三、修法

`resolve()` 的 `^(\d+)$` → `^(-?\d+)$`（支持负值）。

真树效果：`resolve()` 返回 `None` 的枚举从 **1 → 0**；门禁 PASS。

## 四、自测与变异

自测（`.opencode/tmp/sp289_selftest.sh`）三项：真树 PASS /
头文件负值枚举可解析 / 文档负值不匹配 FAIL。

| 变异 | 结果 |
|---|---|
| A：`^(\d+)$`（旧缺陷） | **KILLED** |
| 还原后 | selftest rc=0 |

## 五、C0

本轮**无 C 代码改动**（Python 门禁）；编译门不适用。
`check-doc-enums.py` 真树 PASS；17 个门禁全部 PASS。

## 六、未验证

- 未验证 `resolve()` 对**十六进制值**（`0x1`）的处理（真树 0 个）；
- 未验证 `members_of` 对**含逗号表达式**的处理（C 枚举不允许）。
