# SP296 — `check-doc-field-comments.py` 的 `gaps` 报告截断

## 背景

SP295 收尾候选：`check-doc-signatures.py` 的 `DECL_STAR` 与 `DECL` 重复
匹配（0 个，无缺陷）+ `check-doc-api-comments.py` 的 `decl_lines` 与条件
编译交互（1 个，正确处理）+ `check-doc-field-comments.py` 的 `gaps` 报告。

## 一、排查结论

- **`check-doc-signatures.py`**：`DECL` 与 `DECL_STAR` 在头文件与文档块中
  **0 个重复匹配**——**无缺陷**；
- **`check-doc-api-comments.py`**：`#define` 紧邻声明的处理（`aead_modes.h`
  第 157-158 行）**正确**——**无缺陷**；
- **`check-doc-field-comments.py`**：`gaps` 报告的 `miss[:6]` **截断** →
  **真实缺陷**。

## 二、缺陷

`aead_aead_params` 有 **15 个字段全未注释**，报告只显示前 6 个
（`mode, key, siv_key, raw_key, nonce, nonce_len`）→ 读者**看不到完整
缺失列表**（其余 9 个：`ad, ad_count, in, in_len, out, out_cap, tag,
tag_len, flags`）。

**报告类门禁**，但截断使信息不完整。

## 三、修法

`miss[:6]` → `miss`（打印全部缺失字段）。

真树效果：`aead_aead_params` 显示全部 15 个字段；门禁 PASS。

## 四、自测与变异

自测（`.opencode/tmp/sp296_selftest.sh`）二项：真树 PASS（完整列表）/
8 个未注释字段全部显示。

| 变异 | 结果 |
|---|---|
| A：截断到 6（旧缺陷） | **KILLED** |
| 还原后 | selftest rc=0 |

## 五、C0

本轮**无 C 代码改动**（Python 门禁）；编译门不适用。
`check-doc-field-comments.py` 真树 PASS；17 个门禁全部 PASS。

## 六、未验证

- 未验证超长缺失列表（如 50 个字段）的可读性（当前最多 15 个）；
- 未验证 `gaps` 报告是否被其他门禁消费（当前仅打印）。
