# SP302 — `check-doc-orphans.py` 的白名单改为单一事实源

## 背景

SP301 收尾候选：`check-doc-orphans.py` 的 `KNOWN` 白名单与
`check-doc-macro-usage.py` 的 `WHITELIST` 一致性（两处独立维护）。

## 一、排查结论

两处白名单**成员完全一致**（10 个），但 `check-doc-orphans.py` 的 `KNOWN`
是**裸集合**，`check-doc-macro-usage.py` 的 `WHITELIST` 是**带理由的字典**。
两处独立维护 → 违反 C4-C6「禁止重复知识」，且 `KNOWN` 无理由字段（读者
看不到为何 justified）。

## 二、缺陷

**重复知识**：`check-doc-orphans.py` 的 `KNOWN` 硬编码 10 个宏名，与
`check-doc-macro-usage.py` 的 `WHITELIST` 重复。新增/删除一个 justified
宏需改两处，存在漂移风险。

## 三、修法

`check-doc-orphans.py` 改为从 `check-doc-macro-usage.py` 导入 `WHITELIST`：
`KNOWN = set(WHITELIST)`。`check-doc-macro-usage.py` 有 `__main__` 门，
导入不触发其报告。单一事实源，理由只在一处维护。

## 四、自测与变异

自测（`.opencode/tmp/sp302_selftest.sh`）两项：真树 PASS / `KNOWN` 跟随
导入的 `WHITELIST`（新增白名单条目 → 该宏不再被报告为孤儿）。

| 变异 | 结果 |
|---|---|
| A：硬编码 `KNOWN`（旧缺陷） | **KILLED** |
| 还原后 | selftest rc=0 |

## 五、C0

本轮**无 C 代码改动**（Python 门禁）；编译门不适用。
`check-doc-orphans.py` 真树 PASS；17 个门禁全部 PASS。

## 六、未验证

- 未验证 `check-doc-macro-usage.py` 的 `WHITELIST` 理由是否与
  `check-doc-orphans.py` 的语义完全对应（导入后理由在 orphans 报告中未显示，
  仅显示 "KNOWN (whitelisted elsewhere)"）。
