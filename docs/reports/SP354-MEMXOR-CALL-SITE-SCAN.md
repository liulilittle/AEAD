# SP354 — `aead_memxor` 调用点契约扫描

## 背景

SP353 未验证项——扫描 `aead_memxor` 调用点是否遵守不重叠契约。

## 一、排查结论

- **调用点**：`src/`（生产代码）**无调用**；仅 `tests/soft/test_core_utils.c`
  使用（正常/`dst == src`/NULL）；
- **公开 API**：`include/aead/aead_common.h:436`（`AEAD_API`）+ 文档化
  （`docs/api/aead_common.en.md:356-364`、`docs/api/aead_common.zh.md`）；
- **契约文档**：`dst` 和 `src` **不得重叠**（`docs/api/aead_common.en.md:364`
  明确声明）；
- **结论**：**无缺陷**（公开 API 保留；契约已文档化）。

## 二、C0

构建零错误零警告；ctest rc=0。

## 三、未验证

- 未验证**外部**调用方是否遵守契约（公开 API，无法扫描）；
- 未验证 `dst == src` 是否违反契约（文档说"不得重叠"，但 `dst == src` 是
  完全重叠——测试 `:265` 使用它，属**边界情况**）。
