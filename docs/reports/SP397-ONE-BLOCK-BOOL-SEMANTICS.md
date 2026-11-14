# SP397 — `one_block` 布尔语义与公开 API 对应审查

## 背景

SP396 未验证项——`one_block` 的 `want_sm4`/`decrypt` 布尔语义。

## 一、排查结论

- **`one_block`**（`src/core/aead_block_api.c:125-151`）：
  - `in == NULL || out == NULL` → `ERR_NULL_PTR`；
  - `block_key_get(key, want_sm4, &bk)`；
  - `in != out && aead_ranges_overlap(...)` → `ERR_OVERLAP`；
  - `decrypt != 0 ? block_decrypt : block_encrypt`；
  - `tmp` 本地 + 错误/成功均 `secure_zero`；
- **调用方**（4 处，与公开 API 一一对应）：
  | API | want_sm4 | decrypt |
  |---|---|---|
  | `aead_aes_encrypt_block:156` | 0 | 0 |
  | `aead_aes_decrypt_block:162` | 0 | 1 |
  | `aead_sm4_encrypt_block:168` | 1 | 0 |
  | `aead_sm4_decrypt_block:174` | 1 | 1 |
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_ranges_overlap` 与 `aead_partial_overlap` 的语义差异
  （SP389 已确认后者）；
- 未验证 `block_key_get` 对 `want_sm4` 的校验（SP375 已确认）。
