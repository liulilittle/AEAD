# SP384 — `aead_secure_zero` 循环边界与 volatile 写入审查

## 背景

SP383 同族——逐行审查 `aead_secure_zero`（`src/core/aead_core.c:104-151`）
的三路径循环边界与 volatile 语义。

## 一、排查结论

- **三路径**（`:111-145`）：
  - `__SIZEOF_INT128__`：前置字节对齐（`& 15`）→ 128 位批量（`>= 16`）
    → 字节收尾；
  - 否则：前置字节对齐（`& 7`）→ 64 位批量（`>= 8`）→ 字节收尾；
- **边界验证**（Python 模拟 630 组合：2 路径 × 37 长度 × 7 对齐）：
  **0 违规**——每路径写入字节数恒等于 `len`，且全缓冲清零；
- **NULL 守卫**：`p == NULL` → return（`:108-110`），不解引用；
- **volatile 语义**：`volatile uint8_t *p`、`volatile aead_wipe128_t *q`、
  `volatile uint64_t *q`——三类写入均 volatile，防编译器消除；
- **测试覆盖**：`tests/soft/test_core_utils.c` `core_secure_zero` 固定
  「精确 len 字节 + 任意对齐」；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_wipe128_t` 的实际定义（应为 16 字节 union/struct）；
- 未验证反汇编下批量写是否被合并为更宽存储（SP351 已确认 `-O3` 下写保留）。
