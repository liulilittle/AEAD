# SP294 — `check-doc-commands.py` 漏扫 `docs/guide/`（递归扫描修复）

## 背景

SP293 收尾候选：`check-doc-commands.py` 的 `--target` 覆盖边界 +
`check-doc-macro-usage.py` 的 `.inc` 后缀扫描。

## 一、排查结论

- **`check-doc-macro-usage.py`**：`.inc` 后缀**未扫描**——但 3 个 `.inc`
  引用的公共宏**同时**在 `.c` 中出现（`.inc` 被 `.c` 包含）→ **无缺陷**
  （0 个"仅 `.inc` 使用"的宏）；
- **`check-doc-commands.py`**：`documented_files()` 只扫 `README.md` 与
  `docs/*.md`——**漏扫 `docs/guide/`**（4 个命令未验证，当前都真实）→
  **真实缺陷**（与 D-615 同族）。

## 二、缺陷

`documented_files()` 用 `os.listdir(docs)` 只取**顶层** `.md` →
`docs/guide/`（4 个命令：`bench_digest` 目标 + `scripts/build-wsl.sh`）
**从未被验证**。

**当前无害**（4 个命令都真实），但**结构性缺陷**：`docs/guide/` 中的
错误命令**不会被检测**。

## 三、修法

`documented_files()` 改为 `os.walk(docs)` **递归**扫描全部 `.md`。

真树仍 PASS（4 个命令都真实）。

## 四、自测与变异

自测（`.opencode/tmp/sp294_selftest.sh`）三项：真树 PASS /
guide 不存在的脚本 FAIL / guide 真实脚本 PASS。

| 变异 | 结果 |
|---|---|
| A：只扫顶层 `docs/*.md`（旧缺陷） | **KILLED** |
| 还原后 | selftest rc=0 |

## 五、C0

本轮**无 C 代码改动**（Python 门禁）；编译门不适用。
`check-doc-commands.py` 真树 PASS；17 个门禁全部 PASS。

## 六、未验证

- 未验证 `docs/api/*.md` 是否也有文档命令（当前 0 个）；
- 未验证 `.inc` 引用的宏未来是否可能"仅 `.inc` 使用"（当前 0 个）。
