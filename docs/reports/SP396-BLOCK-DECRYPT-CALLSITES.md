# SP396 — `block_decrypt` 调用方覆盖与模式层 decrypt ops 使用审查

## 背景

SP395 未验证项——`block_decrypt` 调用方与模式层 decrypt ops。

## 一、排查结论

- **`block_decrypt`/`block_encrypt`**（`src/core/aead_block_api.c`）：
  各 4 处（1 定义 + 3 使用）：
  - `one_block:143`——单块 API，`tmp` 本地 + `secure_zero`；
  - in-place 批量 `:263`——`tmp` 本地 + `secure_zero`；
  - distinct 批量 `:281`——直写 `out`；
- **模式层 decrypt ops**：
  - `aes_decrypt_block` 14 处（`aead_stream.c:176,898`、
    `aead_xts.c:172-173`、`aead_common.c:363-366`、selftest）；
  - `sm4_decrypt_block` 12 处（`aead_stream.c:174,894`、
    `aead_xts.c:165-166`、`aead_common.c:358-361`、selftest）；
  - `aes/sm4_decrypt_blocks` 各 3 处（`aead_ocb.c:395-401`、
    `aead_block_api.c:224,237`）；
  - `aes_cbc_decrypt` 6 处（`aead_stream.c:619,627`、selftest）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `one_block` 的 `decrypt != 0` 布尔语义与公开 API 的对应
  （`aead_aes_decrypt_block` 等）；
- 未验证 `aead_xts.c` 的 `aes_decrypt_block` 调用签名（SP381 已确认
  SM4/AES 签名）。
