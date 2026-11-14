# SP298 — `check-doc-args.py` 的引号未剥离与 `docs/build/` 漏扫

## 背景

SP297 收尾候选：`check-doc-enum-comments.py` 的 `MEMBERISH` 短成员名
（SP279 已修，无新缺陷）+ `check-doc-macro-values.py` 的 `doc_blocks`
围栏过滤（无缺陷）+ `check-doc-api-comments.py` 的 `decl_lines` 与条件
编译（无新缺陷）+ `check-doc-args.py` 的参数捕获。

## 一、排查结论

- **`check-doc-enum-comments.py`**：`MEMBERISH` 短成员名已修（SP279）→ 无缺陷；
- **`check-doc-macro-values.py`**：info 字符串仅 `''/c/cpp` → 无缺陷；
- **`check-doc-api-comments.py`**：`#ifdef __cplusplus` 包裹声明处理正确 → 无缺陷；
- **`check-doc-args.py`**：**两处真实缺陷**。

## 二、缺陷

1. **引号未剥离**：`documented_invocations()` 的参数捕获 `[^\s#`]+`
   **包含尾随引号**（如 `--clean'`）→ 单引号 shell 字符串中的命令
   （`wsl -e bash -lc '... ./scripts/x.sh ...'`）被误判为参数被拒绝；
2. **`docs/build/` 漏扫**：`documented_files()` 只扫 `README.md` 与
   `docs/*.md` → `docs/build/`（7 个调用）与 `docs/guide/`（2 个调用）
   **从未被验证**。

## 三、修法

1. 参数捕获后 `a.strip('\'"')` 剥离首尾引号；
2. `documented_files()` 改为 `os.walk(docs)` 递归扫描。

真树效果：`93 → 102` 个参数（+9）；`4 → 8` 个脚本（+4）；引号已剥离
（`--clean` 而非 `--clean'`）。

## 四、自测与变异

自测（`.opencode/tmp/sp298_selftest.sh`）三项：真树 PASS（102 个）/
单引号命令被接受 / guide 文档被拒绝的参数 FAIL。

| 变异 | 结果 |
|---|---|
| A：不剥离引号（旧缺陷） | **KILLED** |
| B：只扫顶层 `docs/*.md`（旧缺陷） | **KILLED** |
| 还原后 | selftest rc=0 |

## 五、C0

本轮**无 C 代码改动**（Python 门禁）；编译门不适用。
`check-doc-args.py` 真树 PASS；17 个门禁全部 PASS。

## 六、未验证

- 未验证双引号内嵌套单引号（如 `"it's"`）的处理（真树无此形态）；
- 未验证 `docs/api/*.md` 是否也有文档命令（当前 0 个）。
