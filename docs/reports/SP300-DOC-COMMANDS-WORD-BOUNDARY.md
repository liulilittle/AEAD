# SP300 — `check-doc-commands.py` 的 `\b` 前缀阻止 `./` 匹配

## 背景

SP299 收尾候选：`check-doc-commands.py` 的 `strip_comments` 是否误删 `#`
注释行中的命令。排查中先发现更严重的 `\b` 缺陷。

## 一、排查结论

`check-doc-commands.py:56` 的 `re.finditer(r'\b(?:bash|\./)\s*(scripts/...)')`
有与 SP298 **完全相同**的 `\b` 缺陷。

## 二、缺陷

**`\b` 前缀阻止 `./` 匹配**：`\b` 在 `./` 前（`.` 是非单词字符）失败 →
7 个 `./scripts/` 调用（`docs/build/VERIFICATION_BUILD.md`）**从未被验证**。

## 三、修法

正则改 `(?:\bbash|\./)`。真树效果：`4 → 8` 个脚本（+4）。

## 四、自测与变异

自测（`.opencode/tmp/sp300_selftest.sh`）三项：真树 PASS / `./scripts/`
存在的脚本被接受 / `./scripts/` 缺失的脚本被 FAIL。

| 变异 | 结果 |
|---|---|
| A：`\b` 阻止 `./`（旧缺陷） | **KILLED** |
| 还原后 | selftest rc=0 |

## 五、C0

本轮**无 C 代码改动**（Python 门禁）；编译门不适用。
`check-doc-commands.py` 真树 PASS；17 个门禁全部 PASS。

## 六、未验证

- 未验证 `strip_comments` 是否误删 `#` 注释行中的命令（真树 `#` 行内无命令）。
