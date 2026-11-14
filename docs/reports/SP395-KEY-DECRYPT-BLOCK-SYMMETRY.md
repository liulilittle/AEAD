# SP395 — `aead_key_decrypt_block` 对称性审查

## 背景

SP394 同族——`aead_key.c` 的 block 加解密对称性。

## 一、排查结论

- **`aead_key_encrypt_block`**（`src/core/aead_key.c:68`，static）：
  SM4/AES 双路径 + soft 回退（SP394 已审）；
- **调用点**：**1 处**（`:164`）——GCM/CMAC 子密钥推导
  `H = E(K, 0^128)`；
- **`aead_key_decrypt_block`**：**不存在**（`grep -rn` 全库无）——
  设计正确：子密钥推导只需 encrypt 方向；
- **decrypt 方向**由 `aead_block_api.c` 的 `block_decrypt`（SP394
  已审）与模式层（GCM/CCM 等）的 `*_decrypt` ops 承担；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `block_decrypt` 的全部调用方（SP394 聚焦 encrypt）；
- 未验证模式层 decrypt 路径的 ops 使用（如 `aes_decrypt_block`）。
