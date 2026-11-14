# SP407 — `aead_cipher_key_len_ok` 的 switch 覆盖审查

## 背景

SP406 候选——`aead_cipher_key_len_ok` 的枚举-开关对应。

## 一、排查结论

- **定义**（`src/core/aead_core.c`）：
  - `AES_128/192/256` → `key_len ∈ {16,24,32}`；
  - `SM4` → `key_len == AEAD_SM4_KEY_SIZE`；
  - `CHACHA20` → `key_len == AEAD_CHACHA20_KEY_SIZE`；
  - `default`（含 `NONE`/out-of-range）→ 0；
- **枚举**（`include/aead/aead_common.h:213-219`）：
  `NONE=0, AES_128=1, AES_192=2, AES_256=3, SM4=4, CHACHA20=5, COUNT=6`
  ——**5 个有效 cipher 全覆盖**；
- **契约**（`:360`）：`aead_cipher_key_len_ok` "1 when key_len is valid
  for cipher"——default→0 符合；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `AEAD_SM4_KEY_SIZE`/`AEAD_CHACHA20_KEY_SIZE` 的实际值
  （契约断言 16/32）；
- 未验证 AES 的 `key_len ∈ {16,24,32}` 与 `aead_key_init_ex` 的
  一致性（SP376 已确认）。
