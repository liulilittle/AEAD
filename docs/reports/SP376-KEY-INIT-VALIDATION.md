# SP376 — `aead_key_init`/`aead_key_init_ex` 参数校验与失败清零审查

## 背景

SP375 同族——审查 `aead_key_init_ex`（`src/core/aead_key.c:106-195`）的
参数校验、失败清零与 `aead_key_init` 委托。

## 一、排查结论

- **参数校验**（`:119-139`）：
  - `key_ctx == NULL` → `NULL_PTR`；
  - **先清零**（`aead_secure_zero(key_ctx, sizeof)`）再校验；
  - `key == NULL` → `NULL_PTR`；
  - `cipher >= AEAD_CIPHER_COUNT`/`NONE`/`CHACHA20` → `INVALID_ARG`；
  - `!aead_cipher_key_len_ok` → `KEY_LEN`；
  - `backend` 经 `aead_backend_resolve`（失败返回其状态，上下文已清零）；
- **失败卫生**：7 个返回点全部安全（错误时上下文已清零）；
  `aead_key_fail` 清零后返回；临时缓冲区 `zero/h/lstar/ldol` 末尾清零；
- **`aead_key_init`**（`:197-201`）：委托 `init_ex(..., AEAD_BACKEND_AUTO)`；
- **测试覆盖**（`tests/modes/test_modes.c:104-205`）：
  - NULL key_ctx/key、CHACHA20、NONE、COUNT、错误 key_len 全部拒绝；
  - 合法 key 初始化 + H/L_*/L_$/K1/K2 派生；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_sm4_expand_key_auto`/`aead_aes_expand_key_auto` 的内部
  回退逻辑（属另一 helper）；
- 未验证 `backend` 显式指定加速后端时的拒绝路径（测试覆盖 AUTO 路径）。
