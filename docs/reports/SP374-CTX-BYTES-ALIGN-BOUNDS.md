# SP374 — `aead_ctx_bytes`/`aead_ctx_align` 表索引边界审查

## 背景

SP373 同族——审查 `aead_ctx_bytes`（`src/core/aead_core.c:358-366`）与
`aead_ctx_align`（`:368-377`）的表索引边界与 uint16_t 截断风险。

## 一、排查结论

- **表对齐**：`aead_ctx_bytes_table` 19 项与 `AEAD_CTX_KIND_COUNT`（19）
  **逐项对齐**；
- **uint16_t 适配**：18 个 BYTES 宏最大值 896（XTS），全部 ≤ 65535，
  **0 溢出**；
- **`aead_ctx_bytes` 守卫**：`k >= COUNT` → 0（`:362`）；
- **`aead_ctx_align` 守卫**：`k == FREE || k >= COUNT` → 0；否则 64
  （`:372-376`）；
- **测试覆盖**（`tests/soft/test_core_utils.c:412-451`）：
  - 18 个 kind 逐项比对 BYTES 宏；
  - FREE/COUNT/越界 200 → 0；
  - 全部非 FREE kind 非 0；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_ctx_align` 返回 64 是否与实际上下文分配对齐一致
  （需分配器审查）；
- 未验证新增 ctx kind 时表是否同步更新（需回归测试）。
