# SP295 — `check-doc-enum-comments.py` 的多行注释续行误匹配

## 背景

SP294 收尾候选：`check-doc-enum-comments.py` 的 `split_members` 对多行
注释的处理 + `check-doc-macro-values.py` 的 `join_continuations` 对字符串
内续行的处理。

## 一、排查结论

- **`check-doc-macro-values.py`**：`join_continuations` 的 `\\\n[ \t]*`
  仅匹配行尾 `\`——字符串内 `\` 是转义（不跟 `\n`）→ **无缺陷**；
- **`check-doc-enum-comments.py`**：`split_members()` **逐行**调用且
  **无跨行注释状态** → 多行注释的续行（不以 `*` 开头）被当作成员行处理。

## 二、缺陷

多行注释续行如 `BAR, BAZ */`（不以 `*` 开头）：
- 门禁的 `s.startswith('*')` 守卫**不适用**；
- `split_members()` 在逗号处分割 → `BAR` 匹配 `MEMBER` → **误计为成员**。

**当前无害**（真树全部续行以 `*` 开头），但**结构性缺陷**。

## 三、修法

新增**跨行注释状态**：`in_comment` 跟踪，进入 `/*` 未闭合的块后
**跳过全部续行**（直至 `*/`）。

真树 `members: 314`（不变）、`drift: 0`、PASS。

## 四、自测与变异

自测（`.opencode/tmp/sp295_selftest.sh`）三项：真树 PASS（314 个）/
多行注释续行不计入成员（2 个）/ 普通成员仍计数（3 个）。

| 变异 | 结果 |
|---|---|
| A：无 `in_comment` 状态（旧缺陷） | **KILLED** |
| 还原后 | selftest rc=0 |

## 五、C0

本轮**无 C 代码改动**（Python 门禁）；编译门不适用。
`check-doc-enum-comments.py` 真树 PASS；17 个门禁全部 PASS。

## 六、未验证

- 未验证 `in_comment` 对**同行 `/* ... */` 后接成员**的处理
  （真树无此形态）；
- 未验证 `split_members` 对**续行内的 `*/`** 的处理（当前逻辑在
  `*/` 行退出注释状态，该行其余内容被跳过）。
