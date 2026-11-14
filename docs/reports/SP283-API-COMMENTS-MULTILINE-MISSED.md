# SP283 — `check-doc-api-comments.py` 的多行声明漏检（已回退，待下轮修）

## 背景

SP282 收尾候选：`check-doc-api-comments.py` 的 `DECL` 正则漏检。

## 一、漏检确认

`DECL` 用 `re.match`（行首）+ `[^;{]*`（单行内）——**只匹配单行声明**。
真树 548 个 `AEAD_API` 行中：
- **160 个单行声明**被匹配（`decl_total: 160`）；
- **386 个多行声明**（参数换行）**从未被检查**。

探针（`.opencode/tmp/sp283_names.py`）：386 个多行声明名与 160 个单行名
**完全不重叠**——门禁**从未检查**它们的注释覆盖。

## 二、修复尝试（已回退）

改用 `DECL.finditer(text)` + `re.M` 跨行匹配 → `decl_total: 543`（+383）。
但 `no header comment` 从 29 → 134~415（视回退逻辑而定）——**家族链回退
逻辑**在处理多行声明的续行时反复出错（`j` 定位到续行而非边界）。

**关键发现**：多行声明检查**暴露了 31 个真实未文档化 API**
（`in_docs=False`：`aead_eax_stream_init`、`aead_ocb_stream_init`、
`aead_dsa_priv_from_pem` 等）——这些 API 确实**无头文件注释且无文档**。

## 三、决策：回退门禁，下轮专项修

门禁修改**方向正确**（多行声明应被检查），但：
1. 家族链回退逻辑需**系统性重设计**（非单轮可完成）；
2. 修复后暴露 **31 个真实文档缺陷**需**系统性补文档**（非单轮可完成）。

**本轮回退**门禁至原状（`.opencode/backups/check-doc-api-comments.py.20261108T1900Z`），
把 31 个未文档化 API 记入 discover.md，**下轮专项**：
- 重设计家族链回退逻辑（用 `DECL.finditer` 的 `start`/`end` 精确定位）；
- 补 31 个 API 的头文件注释 + 文档。

## 四、C0

本轮**无 C 代码改动**（门禁回退），编译门不适用。
门禁真树 PASS（原状）；17 个门禁全部 PASS。

## 五、未验证

- 未验证 31 个未文档化 API 是否**全部**真实（可能部分在 `docs/api` 的
  非 `docs/` 路径）；
- 未验证 `check-doc-signatures.py` 是否有同型多行声明漏检
  （它用 `DECL` 跨行匹配 `[^;{]*`——已支持多行）。
