# SP392 — `aead_ctx_bytes` / `aead_ctx_align` 调用方覆盖审查

## 背景

SP391 同族候选——两个 ctx 元数据 helper 的调用方覆盖。

## 一、排查结论

- **`aead_ctx_bytes`**（`src/core/aead_core.c:356-366`）：
  - `kind >= AEAD_CTX_KIND_COUNT` → 0；
  - 否则查表 `aead_ctx_bytes_table[k]`；
  - 调用方 2 处：定义自身 + `aead_version.c:69`（自检表遍历，
    `aead_size_table_ok`）；
- **`aead_ctx_align`**（`src/core/aead_core.c:368-377`）：
  - `kind == FREE || kind >= COUNT` → 0；
  - 否则 64；
  - 调用方：定义自身 + **公开 API**（`include/aead/aead_common.h:450`
    `AEAD_API`）+ 测试 3 处（`tests/soft/test_core_utils.c:450-454`）；
- **结论**：**无缺陷**——`aead_ctx_align` 为公开 API（非死代码）。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_ctx_bytes_table` 的全部 18 项与 `aead_size_table_ok`
  的一致性（SP374 已确认）；
- 未验证 `aead_ctx_align` 返回 64 是否与实际分配器对齐一致（SP372 已确认）。
