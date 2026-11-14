# SP287 — `check-doc-enum-comments.py` 的同行多成员漏检

## 背景

SP286 收尾候选：`check-doc-api-comments.py` 的 `decl_lines` 与 `finditer`
交互（SP284 已修）。排查发现 `DECL` 不匹配注释内伪声明（0 个），但
`check-doc-enum-comments.py` 的 `MEMBER` 有**同型漏检**。

## 一、排查结论

`MEMBER` 正则 `^...$`（`re.M`）要求**整行**匹配一个成员——真树
`aead_pq_slhdsa_alg` 有 **12 个成员**写在 6 行（每行 2 个）→ **漏检**
（`members: 302` 而非 `314`）。

**对 drift 判定无害**（12 个成员均无注释），但 `members_total` 计数**失真**。

## 二、修法

新增 `split_members(line)`：按**注释外**逗号分割行，逐 part 匹配 `MEMBER`。
- **注释 part 回附**：`AEAD_X, /* c */` 分割后注释为独立 part，必须
  回附到前一成员（否则 55 个行尾注释被误判 detached）；
- **纯注释 part 不重复计数**（成员 part 已含注释）。

真树 `members: 302 → 314`、`drift: 0`、PASS。

## 三、两处自测缺陷（关键）

1. **初版**：`split_members` 后注释 part 被当作独立 part → `MEMBER.match`
   失败 → 55 个行尾注释误判 detached（**过度报告**）；
2. **修正后**：注释 part 回附前一成员 → `members_total` 从 314 变 369
   （**重复计数**）→ 改为**只设 `member_lines`，不计数**。

## 四、自测与变异

自测（`.opencode/tmp/sp287_selftest.sh`）四项：真树 PASS（`members: 314`）/
同行两成员无注释计数 / 同行两成员带注释计数且无 drift / detached 注释 FAIL。

| 变异 | 结果 |
|---|---|
| A：单成员 `finditer`（旧盲区） | **KILLED** |
| B：无注释回附（55 误报） | **KILLED** |
| 还原后 | selftest rc=0 |

## 五、C0

本轮**无 C 代码改动**（Python 门禁）；编译门不适用。
`check-doc-enum-comments.py` 真树 PASS；17 个门禁全部 PASS。

## 六、未验证

- 未验证 `split_members` 对**多行注释**（`/* ... \n ... */`）的处理
  （真树枚举体内无多行注释）；
- 未验证 `MEMBER` 的 `value` 组对**含逗号的表达式**（如 `= (1 << 2)`）
  的处理（真树无此形态）。
