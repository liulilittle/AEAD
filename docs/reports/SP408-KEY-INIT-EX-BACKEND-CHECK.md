# SP408 — `aead_key_init_ex` 与 `aead_key_init` 差异及 backend 校验审查

## 背景

SP407 候选——两个 init 的差异与 backend 参数校验。

## 一、排查结论

- **`aead_key_init_ex`**（`src/core/aead_key.c:106-195`）：
  1. `key_ctx == NULL` → `ERR_NULL_PTR`；
  2. **`aead_secure_zero(key_ctx, sizeof(*key_ctx))`**——先清零
     （保证失败路径全零）；
  3. `key == NULL` → `ERR_NULL_PTR`；
  4. `cipher >= COUNT || NONE || CHACHA20` → `ERR_INVALID_ARG`
     （ChaCha20 无 schedule）；
  5. `!aead_cipher_key_len_ok` → `ERR_KEY_LEN`；
  6. `aead_backend_resolve(backend, &chosen)` → 失败返回其状态；
- **`aead_key_init`**（`:197-201`）：委托 `_ex(backend=AUTO)`；
- **差异**：`_ex` 暴露 `backend` 参数；`init` 固定 AUTO；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_backend_resolve` 的完整状态集（SP365 已确认）；
- 未验证 `aead_key_init_ex` 全部 7 个返回点（SP376 已确认）。
