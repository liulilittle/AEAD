# SP410 — `aead_key_fail` 错误路径清零完整性审查

## 背景

SP409 候选——`aead_key_init_ex` 的失败路径清零。

## 一、排查结论

- **`aead_key_fail`**（`src/core/aead_key.c:96-100`）：
  `secure_zero(key_ctx, sizeof(*key_ctx))` 后返回失败码；
- **调用点**（1 处，`:166`）：`aead_key_encrypt_block` 失败时；
- **失败路径分析**：
  - `key_ctx`：由 `key_fail` 全清零（含 `expand_key_auto` 写入的
    schedule）——**原始密钥材料全部清零**；
  - `zero`：全零，非秘密；
  - `h`：`E(K,0^128)` 派生常量（成功时存入 key_ctx 的 `H`），
    **非原始密钥**；
  - `lstar`/`ldol`：该路径未写入；
- **可达性**：`aead_key_encrypt_block` 失败仅见于 poison 后端——
  而 poison 已在 `:141-144` 的 `backend_resolve` 提前拦截
  （`ERR_INTERNAL`），故 `:166` 实际**不可达**；
- **结论**：**无缺陷**（防御纵深可加 `h` 清零，但非必需）。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `expand_key_auto` 是否将原始密钥复制到 key_ctx（若复制，
  则 key_fail 的清零是必需的——已确认 schedule 在 key_ctx 内）；
- 未验证 `:166` 不可达性的完整证明（依赖 SP394/SP399 的 poison 语义）。
