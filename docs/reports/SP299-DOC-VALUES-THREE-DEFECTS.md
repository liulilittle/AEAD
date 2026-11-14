# SP299 — `check-doc-values.py` 的三处缺陷

## 背景

SP298 收尾候选：`check-doc-values.py` 的 `documented_invocations()` 是否
也漏扫 `docs/build/`+引号（与 SP298 同族）。

## 一、排查结论

`check-doc-values.py` 有**三处真实缺陷**，其中两处与 SP298 完全同族。

## 二、缺陷

1. **漏扫 `docs/build/` 与 `docs/guide/`**：`documented_files()` 只扫
   `README.md` 与 `docs/*.md` → `docs/build/`（7 个调用）与 `docs/guide/`
   （2 个调用）**从未被验证**（与 SP298 D-624 同族）。
2. **`\b` 前缀阻止 `./` 匹配 + 引号未剥离**：`\b(?:bash|\./)` 的 `\b`
   在 `./` 前（非单词字符）失败 → `./scripts/` 调用**从未被验证**；
   参数捕获 `[^\s#`]+` **包含尾随引号**（如 `--clean'`）（与 SP298 D-623 同族）。
3. **数值守卫正则交替优先级错误**：`r'\$\{?VAR\}?[^\n]*\-eq|\-le|\-ge|\-gt|\-lt'`
   的 `\-le|\-ge|\-gt|\-lt` 分支**未锚定到变量** → 任何位置的 `-gt`
   （如 `while [ $# -gt 0 ]`）都匹配 → **所有标志被误判为 `positive_int`**。
4. **否定模式被误判为枚举**：`case "${JOBS}" in ''|*[!0-9]*) error` 是**否定
   模式**（拒绝非数字），但门禁把它当作 `enum {''}` → `--jobs 4` 被误判
   非法。

## 三、修法

1. `documented_files()` 改 `os.walk(docs)` 递归扫描；
2. 正则改 `(?:\bbash|\./)`；参数 `a.strip('\'"')`；
3. 数值守卫正则的 `\-le|\-ge|\-gt|\-lt` 分支锚定到变量；
4. token 循环识别否定模式（`''`/`!`/`[!`）→ 跳过 enum 提取。

## 四、自测与变异

自测（`.opencode/tmp/sp299_selftest.sh`）三项：真树 PASS（4 个值）/
递归扫描生效（`docs/build/` 值被检查）/ 否定模式 `--jobs 4` 被接受。

| 变异 | 结果 |
|---|---|
| A：只扫顶层 `docs/*.md`（旧缺陷） | **KILLED** |
| B：数值守卫优先级错误（旧缺陷） | **KILLED** |
| C：无否定模式识别（旧缺陷） | **KILLED** |
| 还原后 | selftest rc=0 |

## 五、C0

本轮**无 C 代码改动**（Python 门禁）；编译门不适用。
`check-doc-values.py` 真树 PASS；17 个门禁全部 PASS。

## 六、未验证

- 未验证双引号内嵌套单引号的处理（真树无此形态）；
- 未验证 `docs/api/*.md` 是否也有文档命令（当前 0 个）。
