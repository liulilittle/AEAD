# SP452 — soft ChaCha20 (RFC 8439) 实现审查

## 背景

SP451 候选——soft ChaCha20 实现（此前只审了 selftest 向量，未审具体实现）。

## 一、排查结论

- **`aead_chacha20_block_ietf`**（`src/soft/chacha20_soft.c`）：
  - 常量 "expand 32-byte k"；load key(32B) → counter/nonce(12B)；
  - `aead_chacha_permute`（20 轮，每轮 column+diagonal 8 次 quarter-round）；
  - `aead_chacha_serialize`（in[i] + init[i] 小端输出）；
  - 全部 `aead_secure_zero` 清零 init/work；
- **`aead_chacha20_xor`**：按 64B 块流式 XOR，counter 递增；
- **核心原语**：`aead_rotl32`/`aead_quarter_round`/`aead_chacha_permute`/`aead_chacha_serialize`/`aead_chacha_load_key` 均存在；
- **独立验证**（C 编译，真实编译器）：
  - RFC 8439 §2.3.2 keystream KAT（key/nonce/counter=1 → 64B keystream）**OK**；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `aead_chacha20_xor` 多块计数器递增（块 > 64B）；
- 未验证 `aead_hchacha20_core`；
- 未验证常量时间（quarter-round branch-free，循环上限编译期常数，需反汇编确认）。
