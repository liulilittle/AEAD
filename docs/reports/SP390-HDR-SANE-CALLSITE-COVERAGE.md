# SP390 — `aead_hdr_sane` 调用方覆盖与五重检查审查

## 背景

SP389 同族候选——`aead_hdr_sane` 的调用方与 `state` 上界语义。

## 一、排查结论

- **定义**（`src/core/aead_core.c:385-403`）五重检查：
  1. `ctx == NULL` → 0；
  2. `kind >= AEAD_CTX_KIND_COUNT` → 0；
  3. `magic != AEAD_HDR_MAGIC_BASE ^ kind` → 0；
  4. `abi != AEAD_ABI_VERSION` → 0；
  5. `state <= AEAD_STATE_FINAL`；
- **枚举**（`include/aead/aead_common.h:302-306`）：
  `FREE=0, READY=1, AAD=2, DATA=3, FINAL=4`——`state<=4` 覆盖全部
  合法状态，损坏值 >4 拒绝；
- **调用方**（4 处）：
  - `aead_ctx_kind_of:407` → 失败返回 `FREE`；
  - `aead_ctx_state:415` → 失败返回 `FREE`；
  - `aead_key_sane:427` → 与 `kind==KEY` 组合；
  - （第 4 处为定义自身）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `AEAD_CTX_KIND_COUNT` 的实际值（SP372 已确认 18）；
- 未验证 `AEAD_HDR_MAGIC_BASE` 的具体数值（SP373 已确认布局）。
