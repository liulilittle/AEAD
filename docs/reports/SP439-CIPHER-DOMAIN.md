# SP439 — `aead_cipher_*` 域审查

## 背景

SP438 候选——cipher 域函数。

## 一、排查结论

- **`aead_cipher_block_size`**（`src/core/aead_core.c`）：
  - AES-128/192/256 + SM4 → `AEAD_BLOCK_BYTES`（16）；
  - CHACHA20 → `AEAD_CHACHA20_BLOCK_SIZE`（64）；
  - default → 0；
- **`aead_cipher_key_size`**：
  - AES-128/192/256 → 16/24/32；
  - SM4 → `AEAD_SM4_KEY_SIZE`（16）；
  - CHACHA20 → `AEAD_CHACHA20_KEY_SIZE`（32）；
  - default → 0；
- **`aead_cipher_key_len_ok`**：
  - AES 三档 → `key_len == 16/24/32`（**接受全部三种**，非仅本档）；
  - SM4 → 16；CHACHA20 → 32；
  - default → 0；
- **枚举对齐**：5 cipher（AES_128/192/256/SM4/CHACHA20）全覆盖
  （0 缺失，NONE 由 default 处理）；
- **常量**：`AEAD_BLOCK_BYTES=16`、`AEAD_CHACHA20_BLOCK_SIZE=64`、
  `AEAD_SM4_KEY_SIZE=16`、`AEAD_CHACHA20_KEY_SIZE=32`；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_cipher_key_len_ok` 接受 AES 全部三种长度是否为设计意图
  （AES-128 上下文接受 24/32 字节密钥）；
- 未验证 `AEAD_CIPHER_NONE`/`COUNT` 的 default 路径是否被测试覆盖。
