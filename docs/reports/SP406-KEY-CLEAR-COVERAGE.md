# SP406 — `aead_key_clear` 调用方覆盖与清零完整性审查

## 背景

SP405 候选——`aead_key_clear` 的清零完整性与调用方。

## 一、排查结论

- **定义**（`src/core/aead_core.c:455-461`）：
  - `key_ctx == NULL` → return；
  - `aead_secure_zero(key_ctx, sizeof(*key_ctx))`——清零**整个结构体**；
- **结构体**（`include/aead/aead_common.h:353-358`）：
  `AEAD_KEY_BYTES=384`、`AEAD_KEY_ALIGN=64`、
  `struct aead_key { AEAD_ALIGN(64) uint8_t opaque[384]; }`；
- **清零覆盖**：`sizeof(*key_ctx) == 384`——完整覆盖 `opaque`；
- **调用方**：生产 7 处（`aead_xaes.c:186,212`、
  `aead_keywrap.c:211,273,328`、`aead_tls.c:1083,1155`）+ 测试多处；
- **公开 API**：`include/aead/aead_common.h:395` `AEAD_API`；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `sizeof(aead_key)` 的静态断言（`AEAD_SA` 在 `src/` 未搜到，
  可能用其他宏名）；
- 未验证 7 处生产调用点的上下文（错误路径清零）。
