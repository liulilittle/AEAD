# SP336 — 修复 `gen-kats.py` 的 NameError（脚本完全无法运行）

## 背景

SP335 收尾候选——验证 `gen-kats.py` 的负控路径（文档缺失时是否 fail-closed）。

## 一、缺陷

`gen-kats.py:27` 使用 `ROOT` 但 `:28-29` 才定义：

```python
DOCS = os.environ.get("AEAD_DOCS", os.path.join(ROOT, ...))  # :27 NameError
HERE = os.path.dirname(os.path.abspath(__file__))              # :28
ROOT = os.path.dirname(HERE)                                   # :29
```

**任何情况下脚本都无法运行**（NameError），即使 `$AEAD_DOCS` 存在。

## 二、修复

将 `HERE`/`ROOT` 定义移到 `DOCS` **之前**（`scripts/gen-kats.py:24-31`）。

## 三、验证

- **修复前**：`NameError: name 'ROOT' is not defined`（rc=1）；
- **修复后**：`FATAL: missing source document: .../aead-docs/fips197-orig.txt`
  （rc=1，**fail-closed**）；
- **变异测试**：改回原顺序 → NameError 重现；恢复 → fail-closed。**KILLED**；
- **`py_compile`**：语法 OK；
- **门禁**：18 个文档/代码门禁全部 PASS。

## 四、未验证

- 未验证 `gen-kats.py` 的完整运行（需 `$AEAD_DOCS` 文档，当前缺失）；
- 未验证生成器与 13 个 header 的字节一致性。
