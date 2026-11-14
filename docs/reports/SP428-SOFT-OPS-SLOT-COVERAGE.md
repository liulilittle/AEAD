# SP428 — `aead_soft_ops` 槽位覆盖审查

## 背景

SP427 未验证项——`AEAD_SOFT_OPS_INIT` 的槽位覆盖。

## 一、排查结论

- **`aead_backend_ops`**（`src/core/aead_internal.h:606-631`）：
  **22 字段**（SP394 记的 24 有误——SP394 未实际计数，本轮修正）；
- **`AEAD_SOFT_OPS_INIT`**（`src/core/aead_dispatch.c`）两个变体：
  - 测试 hooks：`AEAD_SOFT_KERNEL(...)` + `soft_count_*`（11 非 NULL）；
  - 无 hooks：`aead_*_soft` + `aead_chacha20_xor`/`aead_poly1305_soft`
    （11 非 NULL）；
  - 各 22 槽（11 NULL + 11 非 NULL）——**与 22 字段完全对齐**；
- **非 NULL 槽**：`aes_encrypt_block`/`aes_decrypt_block`/`aes_ctr`/
  `aes_cbc_encrypt`/`aes_cbc_decrypt`/`sm4_encrypt_block`/
  `sm4_decrypt_block`/`sm4_ctr`/`ghash`/`chacha20_xor`/`poly1305`；
- **NULL 槽**：`gcm_fused`/`xts_bulk`/`aria_blocks`/`camellia_blocks`/
  `des_blocks`/`des_ede3_blocks`/`seed_blocks`/`aes_encrypt_blocks`/
  `aes_decrypt_blocks`/`sm4_encrypt_blocks`/`sm4_decrypt_blocks`
  ——soft 后端不提供，由 dispatcher 回退（符合设计）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `AEAD_SOFT_KERNEL` 宏的展开（应为 soft 内核的计数包装）；
- 未验证 11 个 NULL 槽的回退路径（`ops->X == NULL` → soft 内核）。
