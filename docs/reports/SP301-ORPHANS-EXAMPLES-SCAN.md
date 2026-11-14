# SP301 — `check-doc-orphans.py` 漏扫 `examples/`

## 背景

SP300 收尾候选：系统性排查剩余门禁的 `\b(?:bash|\./)` 同族模式（3/14 已确认）
+ `check-doc-snippets.sh` 的 `documented_files()` 扫描范围。

## 一、排查结论

- **`\b(?:bash|\./)` 同族**：全部门禁仅 3 处（args/values/commands），均已修复 → 无新缺陷；
- **`strip_comments` 误删 `#` 注释行中的命令**：真树 0 个 `#` 行携带命令 → 无缺陷；
- **`check-doc-snippets.sh` glob 漏扫**：`docs/snippets/` 全部匹配 → 无缺陷；
- **`check-doc-pair-consistency.py` 扫描范围**：41 对 en/zh 全覆盖 → 无缺陷；
- **`check-doc-signatures.py` 的 DECL_STAR/DECL 重复匹配**：0 个同时匹配（DECL 要求 `\s+`）→ 无缺陷；
- **`check-doc-orphans.py`**：**真实缺陷**（结构性）。

## 二、缺陷

`check-doc-orphans.py` 的 `all_text` 扫描 SRC/TESTS/DOCS/BENCH，**不扫
`examples/`** → 一个**仅在 `examples/` 使用**的宏会被误报为孤儿。与 SP291
（`check-doc-macro-usage.py` 漏扫 `examples/`）**同族**。当前无害（真树 0 个
此类宏），但**结构性缺陷**。

## 三、修法

新增 `EXAMPLES = os.path.join(ROOT, 'examples')`，`examples_txt = all_text(EXAMPLES)`，
并在孤儿判定中检查 `examples_txt`。真树仍 PASS（0 个新孤儿）。

## 四、自测与变异

自测（`.opencode/tmp/sp301_selftest.sh`）两项：真树 PASS / 仅在 `examples/`
使用的宏不被报告为孤儿（真孤儿仍被报告）。

| 变异 | 结果 |
|---|---|
| A：不扫 `examples/`（旧缺陷） | **KILLED** |
| 还原后 | selftest rc=0 |

## 五、C0

本轮**无 C 代码改动**（Python 门禁）；编译门不适用。
`check-doc-orphans.py` 真树 PASS；17 个门禁全部 PASS。

## 六、未验证

- 未验证 `check-doc-orphans.py` 的 `KNOWN` 白名单与
  `check-doc-macro-usage.py` 的 `WHITELIST` 是否完全一致（两处独立维护）。
