# SP285 — `check-doc-signatures.py` 的 `DECL` 漏检 `*` 紧邻函数名

## 背景

SP284 收尾候选：`check-doc-signatures.py` 的家族链逻辑（是否有 SP284 同型
续行断链）。

## 一、排查结论

`DECL` 用 `re.S` + `finditer(t)`——**已跨行**，无 SP284 同型续行断链。

但发现**另一漏检**：`DECL` 的 `ret` 组与 `name` 组间是 `\s+`（**要求
空格**），而 `AEAD_API const char *aead_foo(...)` 中 `*` 与 `aead_foo`
间**无空格** → **20 个声明漏检**（`aead_extra_name`、`aead_status_str`、
`aead_cipher_name`、`aead_backend_name`、`aead_tls_suite_at` 等）。

## 二、修法

新增 `DECL_STAR`（`ret` 组以 `*` 结尾 + ` *` 分隔），与 `DECL` 并用：
- 头文件字典：`DECL` + `DECL_STAR` 双重扫描；
- 文档块：双重扫描。

**真树**：`semantic signature mismatches: 0`（原 0，无变化——漏检的 20 个
声明在文档中**未被内联**，故无签名对比）。

## 三、自测与变异

自测（`.opencode/tmp/sp285_selftest.sh`）四项：真树 PASS / `*` 紧邻名
匹配 / 错误返回类型 FAIL / 正确签名 PASS。

**一处自测缺陷**：初版用 `\s*`（`DECL` 直接改）→ **过度匹配**（`ret` 组
吞掉 `aead_gcm`，文档散文 `seal`/`open` 被误报为幽灵函数）。改用
`DECL_STAR`（`ret` 必须以 `*` 结尾）后正确。

| 变异 | 结果 |
|---|---|
| A：`DECL_STAR` 删除（旧行为） | **KILLED** |
| B：`DECL_STAR` 不用于头文件字典 | **KILLED** |
| 还原后 | selftest rc=0 |

## 四、C0

本轮**无 C 代码改动**（Python 门禁），编译门不适用。
`check-doc-signatures.py` 真树 PASS；17 个门禁全部 PASS。

## 五、未验证

- 未验证 20 个漏检声明是否**全部**在文档中未内联（真树 0 误报说明当前
  无影响，但未来文档内联时会正确对比）；
- 未验证 `DECL_STAR` 是否与 `DECL` **重复匹配**同一声明（`const char *x`
  形式 `DECL` 不匹配 → 无重复）。
