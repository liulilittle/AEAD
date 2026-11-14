# SP382 — 密钥材料路径 `secure_zero` 覆盖审查

## 背景

SP381 未验证项——核对 `aead_key.c` 与 clear 函数的 `secure_zero` 覆盖。

## 一、排查结论

- **`aead_key.c`**：
  - `aead_key_fail`：清零 key_ctx 后返回错误（`:96-100`）；
  - `aead_key_init_ex`：先清零再校验；末尾清零 `zero/h/lstar/ldol`
    临时缓冲区（`:126,190-193`）；
  - `aead_key_encrypt_block`/`aead_key_init`：不持有密钥材料，无需清零；
- **clear 函数**：35 个 clear/cleanup 函数含 `secure_zero`，覆盖
  `src/aead/`（ccm/ccp/eax/gcm/ocb/siv）、`src/core/`（key_clear）、
  `src/modes/`（chacha20/cmac/ghash/polyval/poly1305/stream/tls）、
  `src/soft/` 等；
- **`aead_key_decrypt_block` 不存在**：每文件头注释说明只需 encrypt
  方向（所有 eager 常量从 `E(K, 0^128)` 开始），非缺陷；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 35 个 clear 函数是否覆盖全部上下文类型（需逐类型核对）；
- 未验证 `aead_key_init_ex` 中 `aead_key_encrypt_block` 失败时的清零
  （经 `aead_key_fail` 已确认）。
