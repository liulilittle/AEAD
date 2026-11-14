# SP400 — `aead_cipher_block_size` 的 switch 覆盖审查

## 背景

SP399 候选——`aead_cipher_block_size` 的枚举-开关对应。

## 一、排查结论

- **定义**（`src/core/aead_core.c`）：
  - `AES_128/192/256/SM4` → `AEAD_BLOCK_BYTES`（16）；
  - `CHACHA20` → `AEAD_CHACHA20_BLOCK_SIZE`（32）；
  - `default`（含 `NONE`）→ 0；
- **枚举**（`include/aead/aead_common.h:213-219`）：
  `NONE=0, AES_128=1, AES_192=2, AES_256=3, SM4=4, CHACHA20=5, COUNT=6`
  ——**6 个值，switch 覆盖 5 个**（`NONE` 走 default → 0，符合
  头文件 `:368` "0 for AEAD_CIPHER_NONE or out of range" 契约）；
- **契约**（`include/aead/aead_common.h:364-368`）：never negative、
  never faults；16 for SM4、32 for ChaCha20、0 for NONE/out-of-range；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `AEAD_CHACHA20_BLOCK_SIZE` 的实际值（契约断言 32）；
- 未验证 `AEAD_BLOCK_BYTES` 的实际值（契约断言 16）。
