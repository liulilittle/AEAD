# SP279 — 白名单静默扩充与短成员名盲区

## 背景

SP278 收尾候选：两处白名单/命名盲区——
`check-doc-pair-consistency.py` 的 whitelist 未验证、
`check-doc-enum-comments.py` 的 `MEMBERISH` 正则 `{2,}` 漏短成员名。

## 一、两处盲区

| # | 盲区 | 探针结果 |
|---|---|---|
| 1 | whitelist 条目**未验证**——可被静默扩充（加入不差异的块） | whitelist `{0}` 但块 0 不差异 → 旧行为 PASS |
| 2 | `MEMBERISH = \bAEAD_[A-Z0-9_]{2,}\b` 要求 ≥2 字符 → `AEAD_B` 不匹配 | `/* Documents the AEAD_B member. */` → 被当成 group header → PASS |

**真树 whitelist 恰好匹配**（`actual=[1] whitelist=[1]`），但门禁**未验证**这点。

## 二、修法

1. **whitelist 验证**：计算 `differing`（真实差异块），验证 `extra = wl - differing`
   为空；非空 → FAIL（`stale or silently expanded`）。
2. **`MEMBERISH` 正则**：`{2,}` → `+`（允许单字符成员名）。

## 三、自测与变异

自测（`.opencode/tmp/sp279_selftest.sh`）八项：pair-consistency 四项
（真树 PASS / whitelist 不差异 FAIL / 索引陈旧 FAIL / 真实差异 FAIL）+
enum-comments 四项（真树 PASS / `AEAD_B` FAIL / `AEAD_LONG` FAIL /
group header PASS）。

**两处自测缺陷（关键）**：
- 初版用 `printf '%s\n' "$FIX/gate.py"` 把**文件名**当内容 sed → `SyntaxError`；
  改为 `sed ... "$FIX/gate.py"`（直接读文件）。
- 初版 `mut3` 基于已含 `{0}` 的 `mut2` 生成 → whitelist 变成 `{0}` 而非 `{2}`；
  改为基于**原始 `mut`** 生成。

| 变异 | 结果 |
|---|---|
| A：whitelist 未验证（旧行为） | **KILLED** |
| B：`MEMBERISH` 要求 2+ 字符 | **KILLED** |
| 还原后 | selftest rc=0 |

## 四、C0

本轮**无 C 代码改动**（Python 门禁），编译门不适用。
两个门禁真树 PASS；17 个门禁全部 PASS。

## 未验证

- 未测 whitelist 条目的**注释**是否仍准确（`# zh defers the state enum`）；
- 未测 `check-doc-field-comments.py` 是否有同型 `MEMBERISH` 盲区；
- 未测 `docs/` 目录（非 `docs/api`）的 en/zh 配对是否有 whitelist。
