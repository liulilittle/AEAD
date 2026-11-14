# SP373 — `aead_hdr_sane` 四重检查与 hdr 字段边界审查

## 背景

SP372 同族——审查 `aead_hdr_sane`（`src/core/aead_core.c:385-403`）的
检查逻辑与 `aead_hdr`（`src/core/aead_internal.h:43-54`）字段布局。

## 一、排查结论

- **hdr 布局**（`:43-54`）：magic(4) + abi/kind/state/flags/cipher/backend/
  rounds/key_len(8×1) + reserved(4) = **16 字节**，静态断言 `hdr_is_16`
  存在；
- **`aead_hdr_sane` 五重检查**（`:385-403`）：
  1. `ctx == NULL` → 0；
  2. `kind >= AEAD_CTX_KIND_COUNT`（19）→ 0；
  3. `magic != AEAD_HDR_MAGIC_BASE ^ kind` → 0；
  4. `abi != AEAD_ABI_VERSION` → 0；
  5. `state > AEAD_STATE_FINAL`（4）→ 0；
  - **全部存在**；
- **字段容量**：kind/state 均 uint8_t，可容纳 0..19/0..4；
- **magic 基值**：`0x41454144`（"AEAD" ASCII）；
- **测试覆盖**（`tests/soft/test_core_utils.c:402-487`）：
  - `aead_ctx_kind_of(NULL)` → FREE；
  - 未初始化/损坏上下文 → FREE；
  - 合法上下文 → 正确 kind；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `reserved` 字段是否被强制为零（当前仅靠 memset）；
- 未验证 `flags`/`cipher`/`backend` 字段的合法性检查（hdr_sane 只查
  kind/magic/abi/state 四重）。
