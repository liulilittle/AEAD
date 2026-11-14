# SP280 — `check-doc-macro-usage.py` 的白名单空 reason 盲区

## 背景

SP279 收尾候选：`check-doc-macro-usage.py` 的 `WHITELIST` 只验证
"存在且未使用"，**不验证 reason 非空**——空 reason 会被静默接受
（与 D-582 白名单未验证同族）。

## 一、盲区确认

真树 10 个 reason 全非空（`ast` 扫描确认），但门禁**未验证**：
- 门禁只检查 `name not in defs`（存在）与 `used`（未使用）；
- **不检查 `WHITELIST[name]` 是否非空**。

探针（`.opencode/tmp/sp280_probe6.py`）：真树 + 一个空 reason →
`FAIL whitelist: AEAD_TLS_HRR_RANDOM_BYTES has an empty reason`。

## 二、修法

`WHITELIST` 验证循环新增：
```
if not reason or not reason.strip():
    print('FAIL whitelist: %s has an empty reason' % name)
    problems += 1
    continue
```

## 三、自测与变异

自测（`.opencode/tmp/sp280_selftest.sh`）三项：真树 PASS / 空 reason FAIL /
非空 reason PASS。

**一处自测缺陷（关键）**：初版夹具复制 `scripts/` → `all_text()` 扫到
`check-doc-macro-usage.py`（含全部宏名）→ 9 个白名单宏报"now USED"。
改为**不复制 `scripts/`** 后正确（`FAIL -- 1 whitelist problem(s)`）。

| 变异 | 结果 |
|---|---|
| A：空 reason 检查禁用 | **KILLED** |
| B：空字符串 reason 被接受（只查 `None`） | **KILLED** |
| 还原后 | selftest rc=0 |

## 四、C0

本轮**无 C 代码改动**（Python 门禁），编译门不适用。
`check-doc-macro-usage.py` 真树 PASS；17 个门禁全部 PASS。

## 未验证

- 未测 `check-doc-orphans.py` 的 `KNOWN` set 是否有同型"空理由"问题
  （`KNOWN` 是 set，无 reason 字段——设计上就是"已验证过的名单"）；
- 未测 `WHITELIST` 的 reason 是否**准确**（门禁只查非空，不查内容）。
