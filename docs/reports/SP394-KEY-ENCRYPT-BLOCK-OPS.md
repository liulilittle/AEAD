# SP394 — `aead_key_encrypt_block` 的 ops 调用完整性审查

## 背景

SP381/SP393 同族——`aead_key_encrypt_block` 的 ops 字段使用与回退。

## 一、排查结论

- **定义**（`src/core/aead_key.c`）：
  - `h->cipher == SM4` → `ops->sm4_encrypt_block`（NULL 则
    `aead_sm4_encrypt_block_soft` + `note_use(SOFT)`）；
  - 否则 → `ops->aes_encrypt_block`（NULL 则
    `aead_aes_encrypt_block_soft` + `note_use(SOFT)`）；
- **`aead_backend_ops`**（`src/core/aead_internal.h:606-631`）：24 字段，
  APPEND-ONLY 契约（NULL = 无加速，调用方回退 portable）；
- **`aead_ops_for`**（`:634`）：never NULL，总是返回可用表；
- **同型实现**：`src/core/aead_block_api.c:78-98` 的 `block_encrypt`
  与 `aead_key_encrypt_block` **模式一致**（SM4/AES 双路径 + NULL 回退
  + note_use）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_ops_for` 对全部 13 后端返回非 NULL（SP365 已确认）；
- 未验证 `sm4_encrypt_block`/`aes_encrypt_block` 在各后端表的实际
  NULL 分布（SP364 已确认表对齐）。
